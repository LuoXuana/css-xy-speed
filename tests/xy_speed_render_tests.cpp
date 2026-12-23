// Real renderer integration in a hidden window; never attaches to a game or
// sends desktop input. DXVK uses the exact runtime supplied on the command line.
#include "../src/xy_speed.cpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
struct DeviceUnavailable : std::runtime_error { using std::runtime_error::runtime_error; };
void Require(bool condition,const char* message) {
    if (!condition) throw std::runtime_error(message);
}
bool ContainsCaseInsensitive(const char* haystack,const char* needle) {
    if (!haystack || !needle) return false;
    std::string h(haystack), n(needle);
    for (char& ch : h) ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (char& ch : n) ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return h.find(n)!=std::string::npos;
}
bool IsVirtualOrRemoteAdapter(const D3DADAPTER_IDENTIFIER9& id) {
    for (const char* tag : {"gameviewer","remote","basic display","basic render","virtual","rdp","parsec","mirror"}) {
        if (ContainsCaseInsensitive(id.Description,tag) || ContainsCaseInsensitive(id.DeviceName,tag)) return true;
    }
    return false;
}
std::string FormatHResult(HRESULT hr) {
    std::ostringstream oss;
    oss<<"0x"<<std::hex<<static_cast<unsigned long>(hr);
    return oss.str();
}
struct ReleaseCom {
    template<class T> void operator()(T* object) const { if (object) object->Release(); }
};
template<class T> using Com=std::unique_ptr<T,ReleaseCom>;
unsigned endSceneCalls{};
HRESULT WINAPI CountEndScene(IDirect3DDevice9* device) {
    ++endSceneCalls;
    return OnEndScene(device);
}
void RenderAndCheckPixels(IDirect3DDevice9* device) {
    settings={.5f,.5f,32.f,2};
    const auto now=GetTickCount64();
    cssxy::ObserverSpeed track;
    cssxy::ObserverPosition position{37,1.f,{0,0,0},0};
    track.Update(position,100);
    position.origin.x=125; position.simulationTime=1.125f;
    const auto first=track.Update(position,225);
    position.origin.x+=118.75f; position.simulationTime=1.25f;
    const auto second=track.Update(position,350);
    Sample before{first.xy,now,true,first.step}; before.target=first.target;
    Sample after{second.xy,now,true,second.step}; after.target=second.target;
    sample=TrackPhysicsSample(after,before);
    Require(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff000000,1.f,0)),"clear render target");
    Require(SUCCEEDED(device->BeginScene()),"begin scene");
    Draw(device); // Same HUD code; foreground gating is in the EndScene callback.
    Require(context && actualDevice==device,"HUD initializes on the selected device");
    Require(SUCCEEDED(device->EndScene()),"end scene");

    IDirect3DSurface9* targetRaw{};
    Require(SUCCEEDED(device->GetRenderTarget(0,&targetRaw)),"get HUD render target");
    Com<IDirect3DSurface9> target(targetRaw);
    D3DSURFACE_DESC desc{};
    Require(SUCCEEDED(target->GetDesc(&desc)),"get target format");
    Require(desc.Format==D3DFMT_X8R8G8B8 || desc.Format==D3DFMT_A8R8G8B8 ||
        desc.Format==D3DFMT_A2R10G10B10,"supported 8-bit or HDR 10-bit readback format");
    IDirect3DSurface9* copyRaw{};
    Require(SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,
        D3DPOOL_SYSTEMMEM,&copyRaw,nullptr)),"create readback surface");
    Com<IDirect3DSurface9> copy(copyRaw);
    Require(SUCCEEDED(device->GetRenderTargetData(target.get(),copy.get())),"read rendered HUD pixels");
    D3DLOCKED_RECT locked{};
    Require(SUCCEEDED(copy->LockRect(&locked,nullptr,D3DLOCK_READONLY)),"lock rendered pixels");
    unsigned redPixels{};
    for (UINT y=0;y<desc.Height;++y) {
        const auto row=static_cast<const unsigned char*>(locked.pBits)+y*locked.Pitch;
        for (UINT x=0;x<desc.Width;++x) {
            std::uint32_t pixel{};
            std::memcpy(&pixel,row+x*4,sizeof(pixel));
            const bool hdr=desc.Format==D3DFMT_A2R10G10B10;
            const auto red=hdr?((pixel>>20)&1023)*255/1023:(pixel>>16)&255;
            const auto green=hdr?((pixel>>10)&1023)*255/1023:(pixel>>8)&255;
            const auto blue=hdr?(pixel&1023)*255/1023:pixel&255;
            if (red>180 && green<150 && blue<150) ++redPixels;
        }
    }
    copy->UnlockRect();
    Require(redPixels>20,"actual renderer produces red speed glyph pixels");
}
void ReadbackTargetPixels(IDirect3DDevice9* device,
                          D3DSURFACE_DESC& desc,
                          std::vector<std::uint32_t>& rgbPixels) {
    IDirect3DSurface9* targetRaw{};
    Require(SUCCEEDED(device->GetRenderTarget(0,&targetRaw)),"get HUD render target");
    Com<IDirect3DSurface9> target(targetRaw);
    desc={};
    Require(SUCCEEDED(target->GetDesc(&desc)),"get target format");
    Require(desc.Format==D3DFMT_X8R8G8B8 || desc.Format==D3DFMT_A8R8G8B8 ||
        desc.Format==D3DFMT_A2R10G10B10,"supported 8-bit or HDR 10-bit readback format");
    IDirect3DSurface9* copyRaw{};
    Require(SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,
        D3DPOOL_SYSTEMMEM,&copyRaw,nullptr)),"create readback surface");
    Com<IDirect3DSurface9> copy(copyRaw);
    Require(SUCCEEDED(device->GetRenderTargetData(target.get(),copy.get())),"readback render target");
    D3DLOCKED_RECT locked{};
    Require(SUCCEEDED(copy->LockRect(&locked,nullptr,D3DLOCK_READONLY)),"lock readback surface");
    rgbPixels.resize(static_cast<std::size_t>(desc.Width)*desc.Height);
    const bool hdr=desc.Format==D3DFMT_A2R10G10B10;
    for (UINT y=0;y<desc.Height;++y) {
        const auto row=static_cast<const unsigned char*>(locked.pBits)+y*locked.Pitch;
        for (UINT x=0;x<desc.Width;++x) {
            std::uint32_t pixel{};
            std::memcpy(&pixel,row+x*4,sizeof(pixel));
            const auto red=hdr?((pixel>>20)&1023)*255/1023:(pixel>>16)&255;
            const auto green=hdr?((pixel>>10)&1023)*255/1023:(pixel>>8)&255;
            const auto blue=hdr?(pixel&1023)*255/1023:pixel&255;
            rgbPixels[static_cast<std::size_t>(y)*desc.Width+x]=
                (static_cast<std::uint32_t>(red)<<16) |
                (static_cast<std::uint32_t>(green)<<8) |
                static_cast<std::uint32_t>(blue);
        }
    }
    copy->UnlockRect();
}
void RenderCustomStyleAndCheckPixels(IDirect3DDevice9* device) {
    settings={};
    settings.x=0.5f; settings.y=0.5f; settings.size=36.f; settings.decimals=2;
    settings.showUnit=true;
    settings.colorMode=static_cast<int>(cssxy::HudColorMode::Solid);
    settings.baseColor={0x20,0x90,0xFF};
    settings.textAlpha=1.0f;
    settings.shadowEnabled=false;
    settings.outlineEnabled=true;
    settings.outlineThickness=2.0f;
    settings.outlineAlpha=1.0f;
    settings.outlineColor={0xFF,0xE0,0x20};
    settings.bgEnabled=true;
    settings.bgColor={0x10,0x80,0x40};
    settings.bgAlpha=1.0f;
    settings.bgPaddingX=18.0f;
    settings.bgPaddingY=12.0f;
    settings.bgRounding=4.0f;
    settings.showPeak=true;
    settings.trendIndicator=true;

    const auto now=GetTickCount64();
    Sample custom{};
    custom.xy=512.34f;
    custom.time=now;
    custom.valid=true;
    custom.tick=100.0;
    custom.target=37;
    custom.previousTickXY=480.0f;
    custom.hasPreviousTick=true;
    custom.peakXY=600.0f;
    custom.hasPeak=true;
    sample=custom;

    Require(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff000000,1.f,0)),"clear target for custom style");
    Require(SUCCEEDED(device->BeginScene()),"begin scene for custom style");
    Draw(device);
    Require(SUCCEEDED(device->EndScene()),"end scene for custom style");

    D3DSURFACE_DESC desc{};
    std::vector<std::uint32_t> pixels;
    ReadbackTargetPixels(device,desc,pixels);
    unsigned blueTextPixels{}, greenBgPixels{}, yellowOutlinePixels{};
    for (const auto rgb : pixels) {
        const auto red=(rgb>>16)&255;
        const auto green=(rgb>>8)&255;
        const auto blue=rgb&255;
        if (blue>180 && green>80 && red<90) ++blueTextPixels;
        if (green>90 && red<50 && blue<100) ++greenBgPixels;
        if (red>180 && green>160 && blue<90) ++yellowOutlinePixels;
    }
    Require(blueTextPixels>20,"custom #2090FF HUD foreground pixels rendered");
    Require(greenBgPixels>100,"custom background pill pixels rendered");
    Require(yellowOutlinePixels>10,"custom outline pixels rendered");
}
void RenderSettingsUiAndCheck(IDirect3DDevice9* device,HWND window) {
    interactiveMode.store(InteractiveMode::Settings);
    editing.store(true);
    gameWindow.store(window);
    inputQueue.MouseMove(100,100,320,240);
    inputQueue.MouseButton(0,false);
    inputQueue.Key(ImGuiKey_Tab,true);
    inputQueue.Key(ImGuiKey_Tab,false);

    Require(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff000000,1.f,0)),"clear target for Settings UI");
    Require(SUCCEEDED(device->BeginScene()),"begin scene for Settings UI");
    Draw(device);
    Require(context && actualDevice==device,"Settings UI draws on selected device");
    Require(SUCCEEDED(device->EndScene()),"end scene for Settings UI");

    D3DSURFACE_DESC desc{};
    std::vector<std::uint32_t> pixels;
    ReadbackTargetPixels(device,desc,pixels);
    unsigned uiPixels{};
    for (const auto rgb : pixels) {
        if ((rgb&0x00ffffffu)!=0) ++uiPixels;
    }
    Require(uiPixels>500,"Settings UI renders visible non-black window pixels");
}

struct SceneVertex {
    float x, y, z, rhw;
    D3DCOLOR color;
};

struct GammaRampSnapshot {
    bool supported{};
    WORD ramp[3][256]{};
};

GammaRampSnapshot CaptureDesktopGammaRamp() {
    GammaRampSnapshot snapshot{};
    if (HDC hdc = GetDC(nullptr)) {
        if (GetDeviceGammaRamp(hdc, snapshot.ramp)) {
            snapshot.supported = true;
        }
        ReleaseDC(nullptr, hdc);
    }
    return snapshot;
}

void VerifyDesktopGammaRampUnchanged(const GammaRampSnapshot& before, const char* stage) {
    if (!before.supported) return;
    const auto after = CaptureDesktopGammaRamp();
    Require(after.supported && std::memcmp(before.ramp, after.ramp, sizeof(before.ramp)) == 0, stage);
}

void VerifyProbeDeviceNonInterference(IDirect3DDevice9* liveDevice) {
    const auto gammaBefore = CaptureDesktopGammaRamp();
    Require(FindD3DMethods(renderRuntime), "FindD3DMethods succeeds while live device exists");
    if (renderRuntime.vulkan) {
        Require(lastProbeMethod == ProbeMethod::DxvkRtti,
            "FindD3DMethods resolves DXVK methods via RTTI without creating a second Vulkan swapchain");
    } else {
        Require(lastProbeMethod == ProbeMethod::DeviceProbe && lastProbeDeviceType == D3DDEVTYPE_NULLREF,
            "FindD3DMethods probes native D3D9 via D3DDEVTYPE_NULLREF without creating a hardware swapchain");
    }
    VerifyDesktopGammaRampUnchanged(gammaBefore,
        "Method discovery leaves desktop GDI gamma ramp unchanged");
    Require(liveDevice->TestCooperativeLevel() == S_OK,
        "Method discovery leaves live device cooperative level S_OK");
    const auto table = *reinterpret_cast<void***>(liveDevice);
    Require(table[42] == endTarget && table[16] == resetTarget,
        "Discovered Reset/EndScene match live device vtable");
    IDirect3DDevice9Ex* exDeviceRaw{};
    if (SUCCEEDED(liveDevice->QueryInterface(__uuidof(IDirect3DDevice9Ex), reinterpret_cast<void**>(&exDeviceRaw))) &&
        exDeviceRaw) {
        Com<IDirect3DDevice9Ex> exDevice(exDeviceRaw);
        const auto exTable = *reinterpret_cast<void***>(exDevice.get());
        Require(resetExTarget && exTable[132] == resetExTarget,
            "Discovered ResetEx matches live extended device vtable");
    }
}

void ConfigureSceneQuadPipeline(IDirect3DDevice9* device,
                                DWORD srgbWrite,
                                const D3DVIEWPORT9& vp,
                                const RECT& scissor,
                                UINT stream0Freq) {
    Require(SUCCEEDED(device->SetVertexShader(nullptr)), "clear vertex shader for scene quad");
    Require(SUCCEEDED(device->SetPixelShader(nullptr)), "clear pixel shader for scene quad");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID)), "set fill mode");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_ZENABLE, FALSE)), "disable Z for scene quad");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE)), "disable Z write for scene quad");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE)), "disable alpha test");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE)), "disable alpha blend");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE)), "disable culling");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_LIGHTING, FALSE)), "disable lighting");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_FOGENABLE, FALSE)), "disable fog");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE)), "enable scissor test");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_SRGBWRITEENABLE, srgbWrite)), "set D3DRS_SRGBWRITEENABLE");
    Require(SUCCEEDED(device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, TRUE)), "set D3DSAMP_SRGBTEXTURE");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x7)), "set D3DRS_COLORWRITEENABLE = 0x7");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE)), "set D3DRS_MULTISAMPLEANTIALIAS");
    Require(SUCCEEDED(device->SetTexture(0, nullptr)), "unbind texture 0");
    Require(SUCCEEDED(device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1)), "select diffuse color");
    Require(SUCCEEDED(device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE)), "color arg1 diffuse");
    Require(SUCCEEDED(device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1)), "select diffuse alpha");
    Require(SUCCEEDED(device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE)), "alpha arg1 diffuse");
    Require(SUCCEEDED(device->SetViewport(&vp)), "set custom scene viewport");
    Require(SUCCEEDED(device->SetScissorRect(&scissor)), "set custom scene scissor");
    Require(SUCCEEDED(device->SetStreamSourceFreq(0, stream0Freq)), "set stream 0 frequency");
    Require(SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE)), "set scene quad FVF");
}

void DrawNonHudSceneQuad(IDirect3DDevice9* device, UINT width, UINT height) {
    const float yTop = static_cast<float>(height) * 0.55f;
    const float yBottom = static_cast<float>(height);
    const float xRight = static_cast<float>(width);
    const D3DCOLOR midTone = D3DCOLOR_ARGB(255, 128, 160, 200);
    const SceneVertex quad[4]{
        {0.0f, yTop, 0.0f, 1.0f, midTone},
        {xRight, yTop, 0.0f, 1.0f, midTone},
        {0.0f, yBottom, 0.0f, 1.0f, midTone},
        {xRight, yBottom, 0.0f, 1.0f, midTone},
    };
    Require(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(SceneVertex))),
        "draw non-HUD scene quad");
}

void VerifyNoResetStatePreservationAndPostDrawScene(IDirect3DDevice9* device) {
    // Must execute before any Reset/ResetEx call to test initial no-Reset brightness & state preservation.
    settings = {};
    settings.x = 0.25f;
    settings.y = 0.18f;
    settings.size = 24.0f;
    settings.decimals = 2;
    settings.showUnit = true;
    settings.shadowEnabled = false;
    settings.outlineEnabled = false;
    settings.bgEnabled = false;

    const auto now = GetTickCount64();
    Sample freshSample{};
    freshSample.xy = 345.67f;
    freshSample.time = now;
    freshSample.valid = true;
    freshSample.tick = 50.0;
    freshSample.target = 37;
    sample = freshSample;

    IDirect3DSurface9* bbRaw{};
    Require(SUCCEEDED(device->GetRenderTarget(0, &bbRaw)), "get initial backbuffer for no-Reset test");
    Com<IDirect3DSurface9> bb(bbRaw);
    D3DSURFACE_DESC bbDesc{};
    Require(SUCCEEDED(bb->GetDesc(&bbDesc)), "get backbuffer desc for no-Reset test");

    const D3DVIEWPORT9 sceneVp{0, 0, bbDesc.Width, bbDesc.Height, 0.0f, 1.0f};
    const RECT sceneScissor{0, 0, static_cast<LONG>(bbDesc.Width), static_cast<LONG>(bbDesc.Height)};

    // 1. Clean reference scene draws (no Draw(device) has ever run yet) for SRGBWRITEENABLE = FALSE and TRUE.
    std::array<std::vector<std::uint32_t>, 2> refPixels;
    for (int srgbIdx = 0; srgbIdx < 2; ++srgbIdx) {
        const DWORD srgbWrite = srgbIdx == 0 ? FALSE : TRUE;
        ConfigureSceneQuadPipeline(device, srgbWrite, sceneVp, sceneScissor, 1);
        Require(SUCCEEDED(device->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff000000, 1.f, 0)),
            "clear reference scene target");
        Require(SUCCEEDED(device->BeginScene()), "begin reference scene");
        DrawNonHudSceneQuad(device, bbDesc.Width, bbDesc.Height);
        Require(SUCCEEDED(device->EndScene()), "end reference scene");
        D3DSURFACE_DESC readDesc{};
        ReadbackTargetPixels(device, readDesc, refPixels[static_cast<std::size_t>(srgbIdx)]);
    }

    // 2. Pre-Reset non-default game state preservation with custom IDirect3DVertexDeclaration9.
    const D3DVERTEXELEMENT9 declElements[]{
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        D3DDECL_END()
    };
    IDirect3DVertexDeclaration9* customDeclRaw{};
    Require(SUCCEEDED(device->CreateVertexDeclaration(declElements, &customDeclRaw)) && customDeclRaw,
        "create custom IDirect3DVertexDeclaration9");
    Com<IDirect3DVertexDeclaration9> customDecl(customDeclRaw);

    const D3DVIEWPORT9 customVp{8, 6, bbDesc.Width - 20, bbDesc.Height - 16, 0.1f, 0.9f};
    const RECT customScissor{12, 14, static_cast<LONG>(bbDesc.Width) - 12, static_cast<LONG>(bbDesc.Height) - 10};
    UINT desiredFreq = 1;
    if (SUCCEEDED(device->SetStreamSourceFreq(0, D3DSTREAMSOURCE_INDEXEDDATA | 2))) {
        UINT probedFreq = 0;
        if (SUCCEEDED(device->GetStreamSourceFreq(0, &probedFreq)) &&
            probedFreq == (D3DSTREAMSOURCE_INDEXEDDATA | 2)) {
            desiredFreq = D3DSTREAMSOURCE_INDEXEDDATA | 2;
        }
    }
    Require(SUCCEEDED(device->SetRenderState(D3DRS_SRGBWRITEENABLE, TRUE)), "pre-Draw sRGB write = TRUE");
    Require(SUCCEEDED(device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, TRUE)), "pre-Draw sRGB texture = TRUE");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x7)), "pre-Draw color write = 0x7");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE)), "pre-Draw MSAA = TRUE");
    Require(SUCCEEDED(device->SetViewport(&customVp)), "pre-Draw custom viewport");
    Require(SUCCEEDED(device->SetScissorRect(&customScissor)), "pre-Draw custom scissor");
    Require(SUCCEEDED(device->SetStreamSourceFreq(0, desiredFreq)), "pre-Draw stream 0 freq");
    Require(SUCCEEDED(device->SetVertexDeclaration(customDecl.get())), "pre-Draw custom vertex decl");

    // Capture exact pre-Draw values.
    DWORD preSrgbWrite{}, preSrgbTex{}, preColorWrite{}, preMsaa{};
    D3DVIEWPORT9 preVp{};
    RECT preScissor{};
    UINT preFreq{};
    IDirect3DVertexDeclaration9* preDeclRaw{};
    Require(SUCCEEDED(device->GetRenderState(D3DRS_SRGBWRITEENABLE, &preSrgbWrite)), "get pre sRGB write");
    Require(SUCCEEDED(device->GetSamplerState(0, D3DSAMP_SRGBTEXTURE, &preSrgbTex)), "get pre sRGB tex");
    Require(SUCCEEDED(device->GetRenderState(D3DRS_COLORWRITEENABLE, &preColorWrite)), "get pre color write");
    Require(SUCCEEDED(device->GetRenderState(D3DRS_MULTISAMPLEANTIALIAS, &preMsaa)), "get pre MSAA");
    Require(SUCCEEDED(device->GetViewport(&preVp)), "get pre viewport");
    Require(SUCCEEDED(device->GetScissorRect(&preScissor)), "get pre scissor");
    Require(SUCCEEDED(device->GetStreamSourceFreq(0, &preFreq)), "get pre stream freq");
    Require(SUCCEEDED(device->GetVertexDeclaration(&preDeclRaw)), "get pre vdecl");
    Com<IDirect3DVertexDeclaration9> preDecl(preDeclRaw);
    Require(preDecl.get() == customDecl.get(), "pre vdecl matches custom declaration");

    Require(SUCCEEDED(device->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff000000, 1.f, 0)), "clear for state Draw");
    Require(SUCCEEDED(device->BeginScene()), "begin scene for first-frame no-Reset Draw");
    Draw(device); // First-frame init + HUD draw with NO Reset.
    Require(context && actualDevice == device, "HUD initialized on first no-Reset Draw");

    DWORD postSrgbWrite{}, postSrgbTex{}, postColorWrite{}, postMsaa{};
    D3DVIEWPORT9 postVp{};
    RECT postScissor{};
    UINT postFreq{};
    IDirect3DVertexDeclaration9* postDeclRaw{};
    Require(SUCCEEDED(device->GetRenderState(D3DRS_SRGBWRITEENABLE, &postSrgbWrite)), "get post sRGB write");
    Require(SUCCEEDED(device->GetSamplerState(0, D3DSAMP_SRGBTEXTURE, &postSrgbTex)), "get post sRGB tex");
    Require(SUCCEEDED(device->GetRenderState(D3DRS_COLORWRITEENABLE, &postColorWrite)), "get post color write");
    Require(SUCCEEDED(device->GetRenderState(D3DRS_MULTISAMPLEANTIALIAS, &postMsaa)), "get post MSAA");
    Require(SUCCEEDED(device->GetViewport(&postVp)), "get post viewport");
    Require(SUCCEEDED(device->GetScissorRect(&postScissor)), "get post scissor");
    Require(SUCCEEDED(device->GetStreamSourceFreq(0, &postFreq)), "get post stream freq");
    Require(SUCCEEDED(device->GetVertexDeclaration(&postDeclRaw)), "get post vdecl");
    Com<IDirect3DVertexDeclaration9> postDecl(postDeclRaw);

    Require(postSrgbWrite == preSrgbWrite && postSrgbWrite == TRUE,
        "no-Reset Draw preserves D3DRS_SRGBWRITEENABLE = TRUE bit-for-bit");
    Require(postSrgbTex == preSrgbTex && postSrgbTex == TRUE,
        "no-Reset Draw preserves D3DSAMP_SRGBTEXTURE = TRUE bit-for-bit");
    Require(postColorWrite == preColorWrite && postColorWrite == 0x7u,
        "no-Reset Draw preserves D3DRS_COLORWRITEENABLE = 0x7 bit-for-bit");
    Require(postMsaa == preMsaa && postMsaa == TRUE,
        "no-Reset Draw preserves D3DRS_MULTISAMPLEANTIALIAS bit-for-bit");
    Require(std::memcmp(&postVp, &preVp, sizeof(D3DVIEWPORT9)) == 0,
        "no-Reset Draw preserves custom D3DVIEWPORT9 bit-for-bit");
    Require(EqualRect(&postScissor, &preScissor) != FALSE,
        "no-Reset Draw preserves custom ScissorRect bit-for-bit");
    Require(postFreq == preFreq && postFreq == desiredFreq,
        "no-Reset Draw preserves StreamSourceFreq(0) bit-for-bit");
    Require(postDecl.get() == preDecl.get(),
        "no-Reset Draw preserves custom IDirect3DVertexDeclaration9 bit-for-bit");
    Require(SUCCEEDED(device->EndScene()), "end scene for first-frame no-Reset Draw");

    // Verify zero refcount leak on custom vertex declaration once unbound from the device.
    preDecl.reset();
    postDecl.reset();
    Require(SUCCEEDED(device->SetStreamSourceFreq(0, 1)), "restore stream 0 freq to 1");
    Require(SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE)), "switch to FVF to unbind custom vdecl");
    Require(customDecl.release()->Release() == 0,
        "ImGui DX9 state restore leaves zero leaked references on IDirect3DVertexDeclaration9");

    // 3. Separate FVF case (where GetVertexDeclaration returns nullptr and FVF must not be clobbered).
    IDirect3DVertexDeclaration9* fvfPreDeclRaw{};
    DWORD fvfPreValue{};
    Require(SUCCEEDED(device->GetVertexDeclaration(&fvfPreDeclRaw)), "get vdecl in FVF mode");
    Com<IDirect3DVertexDeclaration9> fvfPreDecl(fvfPreDeclRaw);
    Require(SUCCEEDED(device->GetFVF(&fvfPreValue)) && fvfPreValue == (D3DFVF_XYZRHW | D3DFVF_DIFFUSE),
        "pre-Draw FVF set");
    Require(SUCCEEDED(device->BeginScene()), "begin scene for FVF preservation Draw");
    Draw(device);
    IDirect3DVertexDeclaration9* fvfPostDeclRaw{};
    DWORD fvfPostValue{};
    Require(SUCCEEDED(device->GetVertexDeclaration(&fvfPostDeclRaw)), "get post-Draw vdecl in FVF mode");
    Com<IDirect3DVertexDeclaration9> fvfPostDecl(fvfPostDeclRaw);
    Require(SUCCEEDED(device->GetFVF(&fvfPostValue)), "get post-Draw FVF");
    Require(fvfPostDecl.get() == fvfPreDecl.get() && fvfPostValue == fvfPreValue,
        "no-Reset Draw preserves FVF when last_vdecl is null");
    Require(SUCCEEDED(device->EndScene()), "end scene for FVF preservation Draw");

    // 4. Post-Draw scene draw comparison (no Reset): issue the same scene quad using device's restored state.
    for (int srgbIdx = 0; srgbIdx < 2; ++srgbIdx) {
        const DWORD srgbWrite = srgbIdx == 0 ? FALSE : TRUE;
        ConfigureSceneQuadPipeline(device, srgbWrite, sceneVp, sceneScissor, 1);
        Require(SUCCEEDED(device->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff000000, 1.f, 0)),
            "clear target for post-Draw scene comparison");
        Require(SUCCEEDED(device->BeginScene()), "begin scene for post-Draw comparison");
        Draw(device);
        // Do NOT re-set any pipeline/sRGB/FVF/viewport/scissor state between Draw(device) and scene draw!
        DrawNonHudSceneQuad(device, bbDesc.Width, bbDesc.Height);
        Require(SUCCEEDED(device->EndScene()), "end scene for post-Draw comparison");

        D3DSURFACE_DESC postDesc{};
        std::vector<std::uint32_t> postPixels;
        ReadbackTargetPixels(device, postDesc, postPixels);
        Require(postDesc.Width == bbDesc.Width && postDesc.Height == bbDesc.Height,
            "backbuffer dimensions unchanged");
        const UINT yStart = static_cast<UINT>(static_cast<float>(bbDesc.Height) * 0.60f);
        const UINT yEnd = bbDesc.Height - 4;
        const UINT xStart = 4;
        const UINT xEnd = bbDesc.Width - 4;
        const auto& expected = refPixels[static_cast<std::size_t>(srgbIdx)];
        bool sawNonBlackScene = false;
        for (UINT y = yStart; y < yEnd; ++y) {
            for (UINT x = xStart; x < xEnd; ++x) {
                const std::size_t idx = static_cast<std::size_t>(y) * bbDesc.Width + x;
                if ((postPixels[idx] & 0x00ffffffu) != 0) sawNonBlackScene = true;
                Require(postPixels[idx] == expected[idx],
                    "post-Draw scene RGB matches clean no-Draw reference without Reset");
            }
        }
        Require(sawNonBlackScene, "post-Draw scene quad actually rendered non-black pixels");
    }

    // Restore clean default render states before subsequent standard tests.
    Require(SUCCEEDED(device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE)), "cleanup sRGB write");
    Require(SUCCEEDED(device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE)), "cleanup sRGB tex");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0000000F)), "cleanup color write");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE)), "cleanup MSAA");
    Require(SUCCEEDED(device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE)), "cleanup scissor enable");
    Require(SUCCEEDED(device->SetViewport(&sceneVp)), "cleanup viewport");
    Require(SUCCEEDED(device->SetScissorRect(&sceneScissor)), "cleanup scissor rect");
}

void VerifyOffscreenRtIsolationAndResetRefcounts(IDirect3DDevice9* device,
                                                D3DPRESENT_PARAMETERS& pp,
                                                bool extended) {
    settings = {.5f, .5f, 32.f, 2};
    const auto now = GetTickCount64();
    Sample freshSample{};
    freshSample.xy = 444.44f;
    freshSample.time = now;
    freshSample.valid = true;
    freshSample.tick = 200.0;
    freshSample.target = 37;
    sample = freshSample;

    {
        IDirect3DSurface9* bbRaw{};
        Require(SUCCEEDED(device->GetRenderTarget(0, &bbRaw)), "get backbuffer for offscreen RT test");
        Com<IDirect3DSurface9> backbuffer(bbRaw);
        D3DSURFACE_DESC bbDesc{};
        Require(SUCCEEDED(backbuffer->GetDesc(&bbDesc)), "get backbuffer desc for offscreen RT test");

        IDirect3DTexture9* offscreenTexRaw{};
        HRESULT rtHr = device->CreateTexture(256, 256, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
            D3DPOOL_DEFAULT, &offscreenTexRaw, nullptr);
        if (FAILED(rtHr)) {
            rtHr = device->CreateTexture(256, 256, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8,
                D3DPOOL_DEFAULT, &offscreenTexRaw, nullptr);
        }
        Require(SUCCEEDED(rtHr) && offscreenTexRaw, "create >= 256x256 offscreen RENDERTARGET texture");
        Com<IDirect3DTexture9> offscreenTex(offscreenTexRaw);
        IDirect3DSurface9* offscreenSurfRaw{};
        Require(SUCCEEDED(offscreenTex->GetSurfaceLevel(0, &offscreenSurfRaw)) && offscreenSurfRaw,
            "get offscreen RT level 0 surface");
        Com<IDirect3DSurface9> offscreenSurf(offscreenSurfRaw);

        Require(SUCCEEDED(device->SetRenderTarget(0, offscreenSurf.get())), "bind offscreen RT as RT 0");
        const D3DVIEWPORT9 offscreenVp{0, 0, 256, 256, 0.0f, 1.0f};
        Require(SUCCEEDED(device->SetViewport(&offscreenVp)), "set 256x256 viewport on offscreen RT");
        Require(SUCCEEDED(device->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff000000, 1.f, 0)),
            "clear offscreen RT to black");
        Require(SUCCEEDED(device->BeginScene()), "begin scene on offscreen RT");
        Draw(device); // Must ignore offscreen RT even though viewport >= 200x200 and sample is fresh.
        Require(SUCCEEDED(device->EndScene()), "end scene on offscreen RT");

        D3DSURFACE_DESC rtDesc{};
        std::vector<std::uint32_t> offscreenPixels;
        ReadbackTargetPixels(device, rtDesc, offscreenPixels);
        Require(rtDesc.Width == 256 && rtDesc.Height == 256, "readback came from 256x256 offscreen RT");
        for (const auto rgb : offscreenPixels) {
            Require((rgb & 0x00ffffffu) == 0,
                "offscreen RT remains untouched with zero HUD pixels");
        }

        // Restore backbuffer and verify HUD renders into backbuffer.
        Require(SUCCEEDED(device->SetRenderTarget(0, backbuffer.get())), "restore backbuffer RT 0");
        const D3DVIEWPORT9 bbVp{0, 0, bbDesc.Width, bbDesc.Height, 0.0f, 1.0f};
        Require(SUCCEEDED(device->SetViewport(&bbVp)), "restore backbuffer viewport");
        RenderAndCheckPixels(device);
    }

    // All local offscreen/backbuffer COM pointers are now released.
    // Immediate Reset/ResetEx proves Draw(device) leaked zero COM surface references.
    pp.BackBufferWidth = 512;
    pp.BackBufferHeight = 384;
    if (extended) {
        IDirect3DDevice9Ex* ex{};
        Require(SUCCEEDED(device->QueryInterface(__uuidof(IDirect3DDevice9Ex), reinterpret_cast<void**>(&ex))),
            "query extended device for post-offscreen ResetEx");
        Com<IDirect3DDevice9Ex> extendedDevice(ex);
        Require(SUCCEEDED(ex->ResetEx(&pp, nullptr)),
            "ResetEx succeeds immediately after Draw with zero COM surface leaks");
    } else {
        Require(SUCCEEDED(device->Reset(&pp)),
            "Reset succeeds immediately after Draw with zero COM surface leaks");
    }
}
}

int wmain(int argc,wchar_t** argv) {
    HWND window{};
    HMODULE module{};
    Com<IDirect3D9> api;
    Com<IDirect3DDevice9> device;
    try {
        selfModule=GetModuleHandleW(nullptr);
        const wchar_t* runtimePath{};
        bool extended=false,allowDeviceLostSkip=false;
        for (int i=1;i<argc;++i) {
            const std::wstring argument=argv[i];
            if (argument==L"--ex") extended=true;
            else if (argument==L"--allow-native-device-lost-skip") allowDeviceLostSkip=true;
            else { Require(!runtimePath,"one runtime path expected"); runtimePath=argv[i]; }
        }
        const bool vulkan=runtimePath!=nullptr;
        wchar_t temp[MAX_PATH]{}; GetTempPathW(MAX_PATH,temp);
        directory=std::filesystem::path(temp)/(L"css-xy-render-test-"+std::to_wstring(GetCurrentProcessId()));
        std::filesystem::create_directories(directory);
        module=vulkan?LoadLibraryExW(runtimePath,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS):
            LoadLibraryExW(L"d3d9.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        Require(module!=nullptr,"load selected rendering runtime");
        renderRuntime={module,vulkan};
        const auto preDeviceGamma = CaptureDesktopGammaRamp();
        Require(FindD3DMethods(renderRuntime),"probe selected runtime's device methods");
        if (vulkan) {
            Require(lastProbeMethod == ProbeMethod::DxvkRtti,
                "initial DXVK FindD3DMethods uses RTTI without creating a probe Vulkan device");
        } else {
            Require(lastProbeMethod == ProbeMethod::DeviceProbe && lastProbeDeviceType == D3DDEVTYPE_NULLREF,
                "initial native D3D9 FindD3DMethods selects D3DDEVTYPE_NULLREF");
        }
        VerifyDesktopGammaRampUnchanged(preDeviceGamma,
            "initial FindD3DMethods leaves desktop GDI gamma ramp unchanged");
        Require(RuntimeMethod(endTarget,module) && RuntimeMethod(resetTarget,module),"methods belong to selected runtime");
        if (vulkan) Require(resetExTarget && RuntimeMethod(resetExTarget,module),"DXVK ResetEx discovered");
        Require(!RuntimeMethod(reinterpret_cast<void*>(&CountEndScene),module),"foreign-module method rejected");

        WNDCLASSW wc{};
        wc.lpfnWndProc=DefWindowProcW; wc.hInstance=selfModule; wc.lpszClassName=L"CSS_XY_RENDER_HIDDEN_TEST";
        Require(RegisterClassW(&wc)!=0,"register hidden render window");
        window=CreateWindowW(wc.lpszClassName,L"HUD renderer test",WS_OVERLAPPEDWINDOW,
            0,0,640,480,nullptr,nullptr,selfModule,nullptr);
        Require(window!=nullptr,"create hidden render window");
        D3DPRESENT_PARAMETERS pp{};
        pp.Windowed=TRUE; pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=window;
        // UNKNOWN allows system D3D9 to match an HDR desktop's 10-bit format.
        pp.BackBufferFormat=D3DFMT_UNKNOWN; pp.BackBufferWidth=320; pp.BackBufferHeight=240;
        pp.BackBufferCount=1; pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
        if (extended) {
            using Factory=HRESULT(WINAPI*)(UINT,IDirect3D9Ex**);
            const auto factory=reinterpret_cast<Factory>(GetProcAddress(module,"Direct3DCreate9Ex"));
            IDirect3D9Ex* apiRaw{};
            Require(factory && SUCCEEDED(factory(D3D_SDK_VERSION,&apiRaw)),"create extended D3D9 interface");
            api.reset(apiRaw);
            IDirect3DDevice9Ex* raw{};
            Require(SUCCEEDED(apiRaw->CreateDeviceEx(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
                D3DCREATE_SOFTWARE_VERTEXPROCESSING|D3DCREATE_NOWINDOWCHANGES,&pp,nullptr,&raw)),"create extended device");
            device.reset(raw);
        } else {
            using Factory=IDirect3D9*(WINAPI*)(UINT);
            const auto factory=reinterpret_cast<Factory>(GetProcAddress(module,"Direct3DCreate9"));
            api.reset(factory?factory(D3D_SDK_VERSION):nullptr);
            Require(api!=nullptr,"create standard D3D9 interface");
            IDirect3DDevice9* raw{};
            HRESULT result=D3DERR_NOTAVAILABLE;
            bool allDeviceLost=true;
            bool allSessionUnavailable=true;
            bool sawVirtualAdapter=false;
            UINT totalAdapters=0;
            std::ostringstream probeLog;
            auto recordFailure=[&](const char* apiTag,UINT adapter,const char* desc,DWORD flags,HRESULT hr) {
                allDeviceLost=allDeviceLost && hr==D3DERR_DEVICELOST;
                const bool sessionError=(hr==D3DERR_DEVICELOST || hr==D3DERR_NOTAVAILABLE || hr==D3DERR_INVALIDCALL);
                allSessionUnavailable=allSessionUnavailable && sessionError;
                std::ostringstream line;
                line<<apiTag<<" adapter="<<adapter<<" ("<<(desc?desc:"unknown")<<") flags=0x"
                    <<std::hex<<flags<<std::dec<<" HRESULT="<<FormatHResult(hr);
                std::cerr<<line.str()<<'\n';
                probeLog<<line.str()<<"; ";
            };

            if (!vulkan) {
                const UINT adapterCount=api->GetAdapterCount();
                totalAdapters=adapterCount;
                for (UINT adapter=0;adapter<adapterCount && !raw;++adapter) {
                    D3DADAPTER_IDENTIFIER9 ident{};
                    const char* desc="unknown";
                    if (SUCCEEDED(api->GetAdapterIdentifier(adapter,0,&ident))) {
                        desc=ident.Description;
                        if (IsVirtualOrRemoteAdapter(ident)) sawVirtualAdapter=true;
                    }
                    for (const DWORD flags:{D3DCREATE_SOFTWARE_VERTEXPROCESSING,D3DCREATE_HARDWARE_VERTEXPROCESSING}) {
                        auto candidate=pp;
                        result=api->CreateDevice(adapter,D3DDEVTYPE_HAL,window,
                            flags|D3DCREATE_NOWINDOWCHANGES,&candidate,&raw);
                        if (SUCCEEDED(result)) { pp=candidate; break; }
                        recordFailure("CreateDevice",adapter,desc,flags,result);
                    }
                }
                if (!raw) {
                    using FactoryEx=HRESULT(WINAPI*)(UINT,IDirect3D9Ex**);
                    const auto factoryEx=reinterpret_cast<FactoryEx>(GetProcAddress(module,"Direct3DCreate9Ex"));
                    IDirect3D9Ex* apiExRaw{};
                    if (factoryEx && SUCCEEDED(factoryEx(D3D_SDK_VERSION,&apiExRaw)) && apiExRaw) {
                        Com<IDirect3D9Ex> apiEx(apiExRaw);
                        const UINT exCount=apiEx->GetAdapterCount();
                        if (exCount>totalAdapters) totalAdapters=exCount;
                        for (UINT adapter=0;adapter<exCount && !raw;++adapter) {
                            D3DADAPTER_IDENTIFIER9 ident{};
                            const char* desc="unknown";
                            if (SUCCEEDED(apiEx->GetAdapterIdentifier(adapter,0,&ident))) {
                                desc=ident.Description;
                                if (IsVirtualOrRemoteAdapter(ident)) sawVirtualAdapter=true;
                            }
                            for (const DWORD flags:{D3DCREATE_SOFTWARE_VERTEXPROCESSING,D3DCREATE_HARDWARE_VERTEXPROCESSING}) {
                                auto candidate=pp;
                                IDirect3DDevice9Ex* rawEx{};
                                result=apiEx->CreateDeviceEx(adapter,D3DDEVTYPE_HAL,window,
                                    flags|D3DCREATE_NOWINDOWCHANGES,&candidate,nullptr,&rawEx);
                                if (SUCCEEDED(result)) {
                                    pp=candidate;
                                    raw=rawEx;
                                    api.reset(apiEx.release());
                                    break;
                                }
                                recordFailure("CreateDeviceEx",adapter,desc,flags,result);
                            }
                        }
                    }
                }
            } else {
                for (const DWORD flags:{D3DCREATE_SOFTWARE_VERTEXPROCESSING,D3DCREATE_HARDWARE_VERTEXPROCESSING}) {
                    auto candidate=pp;
                    result=api->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
                        flags|D3DCREATE_NOWINDOWCHANGES,&candidate,&raw);
                    if (SUCCEEDED(result)) { pp=candidate; break; }
                    recordFailure("DXVK CreateDevice",D3DADAPTER_DEFAULT,"DXVK",flags,result);
                }
            }
            if (!vulkan && !raw && allowDeviceLostSkip &&
                (allDeviceLost || ((totalAdapters==0 || sawVirtualAdapter) && allSessionUnavailable))) {
                throw DeviceUnavailable("Native D3D9 HAL unavailable under virtual/disconnected display session: "+probeLog.str());
            }
            if (!raw) std::cerr<<"CreateDevice HRESULT="<<FormatHResult(result)<<'\n';
            Require(raw!=nullptr && SUCCEEDED(result),"create standard device");
            device.reset(raw);
        }
        // DXVK installs its own handler during device creation. Snapshot the
        // renderer's handler immediately before the HUD starts drawing.
        const auto originalWindowHandler=GetWindowLongPtrW(window,GWLP_WNDPROC);
        const auto table=*reinterpret_cast<void***>(device.get());
        Require(table[42]==endTarget && table[16]==resetTarget,"probe methods match actual device");
        VerifyProbeDeviceNonInterference(device.get());
        VerifyNoResetStatePreservationAndPostDrawScene(device.get());
        Require(MH_Initialize()==MH_OK,"initialize test hooks"); minhookReady=true;
        Require(CreateHook(endTarget,reinterpret_cast<void*>(&CountEndScene),reinterpret_cast<void**>(&originalEndScene),endCreated),"hook EndScene");
        Require(CreateHook(resetTarget,reinterpret_cast<void*>(&OnReset),reinterpret_cast<void**>(&originalReset),resetCreated),"hook Reset");
        if (resetExTarget)
            Require(CreateHook(resetExTarget,reinterpret_cast<void*>(&OnResetEx),reinterpret_cast<void**>(&originalResetEx),resetExCreated),"hook ResetEx");
        Require(MH_EnableHook(MH_ALL_HOOKS)==MH_OK,"enable test hooks");
        RenderAndCheckPixels(device.get());
        Require(GetWindowLongPtrW(window,GWLP_WNDPROC)==originalWindowHandler && !previousWndProc.load(),
            "normal HUD rendering never subclasses or intercepts the game window");
        Require(endSceneCalls==1,"actual EndScene intercepted once");
        pp.BackBufferWidth=400; pp.BackBufferHeight=300;
        if (extended) {
            IDirect3DDevice9Ex* ex{};
            Require(SUCCEEDED(device->QueryInterface(__uuidof(IDirect3DDevice9Ex),reinterpret_cast<void**>(&ex))),"query extended device");
            Com<IDirect3DDevice9Ex> extendedDevice(ex);
            Require(SUCCEEDED(ex->ResetEx(&pp,nullptr)),"ResetEx succeeds with HUD resources invalidated");
        } else Require(SUCCEEDED(device->Reset(&pp)),"Reset succeeds with HUD resources invalidated");
        RenderAndCheckPixels(device.get());
        Require(endSceneCalls==2,"drawing and hooks survive device reset");

        // M3: Verify custom color/alpha/bg pill/outline pixel output and Settings UI survival across Reset/ResetEx.
        RenderCustomStyleAndCheckPixels(device.get());
        RenderSettingsUiAndCheck(device.get(),window);
        pp.BackBufferWidth=480; pp.BackBufferHeight=360;
        if (extended) {
            IDirect3DDevice9Ex* ex{};
            Require(SUCCEEDED(device->QueryInterface(__uuidof(IDirect3DDevice9Ex),reinterpret_cast<void**>(&ex))),"query extended device for Settings UI reset");
            Com<IDirect3DDevice9Ex> extendedDevice(ex);
            Require(SUCCEEDED(ex->ResetEx(&pp,nullptr)),"ResetEx succeeds with Settings UI open");
        } else Require(SUCCEEDED(device->Reset(&pp)),"Reset succeeds with Settings UI open");
        RenderSettingsUiAndCheck(device.get(),window);
        EndInteractiveMode();
        Require(endSceneCalls==5,"custom style and Settings UI survive device reset");

        VerifyOffscreenRtIsolationAndResetRefcounts(device.get(), pp, extended);
        Require(endSceneCalls==7,"offscreen RT isolation and backbuffer draw intercepted EndScene");

        Require(Cleanup(),"renderer hooks, resources and window handler tear down");
        Require(!context && !actualDevice && activeCallbacks.load()==0,"renderer references cleared");
        device.reset(); api.reset();
        DestroyWindow(window); window=nullptr;
        UnregisterClassW(wc.lpszClassName,selfModule);
        FreeLibrary(module); module=nullptr;
        std::filesystem::remove(directory/"xy-speed.log");
        std::filesystem::remove(directory);
        std::cout<<"PASS: "<<renderRuntime.Name()<<(extended?" Ex":"")
            <<" method ownership, EndScene hook, real HUD pixels, device reset and teardown\n";
        return 0;
    } catch (const DeviceUnavailable& error) {
        Cleanup(); device.reset(); api.reset();
        if (window) DestroyWindow(window);
        if (module) FreeLibrary(module);
        std::cerr<<"SKIP: "<<error.what()<<'\n';
        return 77;
    } catch (const std::exception& error) {
        Cleanup(); device.reset(); api.reset();
        if (window) DestroyWindow(window);
        if (module) FreeLibrary(module);
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
