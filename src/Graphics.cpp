#include "ModMenu/App.h"
#include "ModMenu/PixelFont.h"
#include "ModMenu/InputOwnership.h"
#include "ModMenu/I18n.h"
#include <d3d11.h>
#include <d3d11on12.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wincodec.h>
#include <MinHook.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <algorithm>
#include <cmath>
#include <imm.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace be::graphics {
namespace {
// Japanese plus punctuation, arrows and shapes used by the menu. Characters
// met later (mod names, READMEs, typed text) are added by noteText().
std::vector<ImWchar> extraChars;
std::vector<bool> requestedGlyphs(0x10000), knownGlyphs;
bool glyphsDirty{};
ULONGLONG lastGlyphBuild{};
ImWchar const* glyphRanges(ImGuiIO& io) {
    static ImVector<ImWchar> ranges;
    static std::size_t built=std::size_t(-1);
    if(built!=extraChars.size()) {
        ranges.clear();
        ImFontGlyphRangesBuilder builder;builder.AddRanges(io.Fonts->GetGlyphRangesJapanese());
        builder.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
        builder.AddText(i18n::glyphText().c_str());
        static ImWchar const extra[]={0x2000,0x206F,0x2190,0x21FF,0x2500,0x257F,0x25A0,0x25FF,0};
        builder.AddRanges(extra);
        for(auto c:extraChars)builder.AddChar(c);
        builder.BuildRanges(&ranges);built=extraChars.size();
    }
    return ranges.Data;
}
// Only the characters added at run time, for the fallback fonts.
ImWchar const* extraRanges() {
    static ImVector<ImWchar> ranges;
    static std::size_t built=std::size_t(-1);
    if(built!=extraChars.size()) {
        ranges.clear();ImFontGlyphRangesBuilder builder;
        for(auto c:extraChars)builder.AddChar(c);
        builder.BuildRanges(&ranges);built=extraChars.size();
    }
    return ranges.Data;
}
// The game's pixel font. Its glyphs are kept, so that new characters do not cost all of them again.
struct {
    std::vector<PixelGlyph> glyphs;
    std::vector<int> rects;
    std::size_t extras{};
    int scale{};
    bool chinese{};
} pixelFonts[2];   // the menu's, and one scale down for the medium mod list
std::vector<unsigned char> gameFont;
ImFont* smaller{};
ImFont* addPixelFont(int slot,int scale,bool chinese) {
    static bool read{};
    if(!read){read=true;gameFont=readGameFont();}
    auto& pixel=pixelFonts[slot];
    if(gameFont.empty())return nullptr;
    auto& io=ImGui::GetIO();
    if(pixel.scale!=scale || pixel.chinese!=chinese || pixel.glyphs.empty()) {
        pixel.scale=scale;pixel.chinese=chinese;
        pixel.glyphs=pixelGlyphs(gameFont,scale,glyphRanges(io),chinese);
    } else if(pixel.extras!=extraChars.size()) {
        ImFontGlyphRangesBuilder builder;ImVector<ImWchar> added;
        for(auto i=pixel.extras;i<extraChars.size();++i)builder.AddChar(extraChars[i]);
        builder.BuildRanges(&added);
        for(auto& glyph:pixelGlyphs(gameFont,scale,added.Data,chinese))pixel.glyphs.push_back(std::move(glyph));
    }
    pixel.extras=extraChars.size();
    if(pixel.glyphs.empty())return nullptr;
    static constexpr ImWchar one[]={'A','A',0};   // ImGui wants a source; the glyphs below replace it
    ImFontConfig options;options.FontDataOwnedByAtlas=false;
    auto* font=io.Fonts->AddFontFromMemoryTTF(gameFont.data(),int(gameFont.size()),float(9*scale),&options,one);
    pixel.rects.clear();
    if(!font)return nullptr;
    for(auto const& g:pixel.glyphs)   // one pixel of room, so that neighbours do not bleed in
        pixel.rects.push_back(io.Fonts->AddCustomRectFontGlyph(font,g.ch,g.w+1,g.h+1,g.advance,{float(g.x),float(g.y)}));
    return font;
}
void paintPixelFont(int slot) {
    auto& pixel=pixelFonts[slot];
    auto& atlas=*ImGui::GetIO().Fonts;
    if(!atlas.TexPixelsAlpha8)return;
    for(std::size_t i=0;i<pixel.rects.size();++i) {
        auto const* r=atlas.GetCustomRectByIndex(pixel.rects[i]);auto const& g=pixel.glyphs[i];
        if(!r->IsPacked())continue;
        for(int y=0;y<g.h;++y)std::copy_n(g.alpha.data()+std::size_t(y)*g.w,g.w,atlas.TexPixelsAlpha8+(r->Y+y)*atlas.TexWidth+r->X);
    }
}
template<class T> void release(T*& object) { if(object){object->Release();object=nullptr;} }
struct Buffer { ID3D11Resource* resource{};ID3D11RenderTargetView* view{}; };
std::vector<Buffer> surfaces;
ID3D11Device* device{};ID3D11DeviceContext* context{};ID3D11On12Device* bridge{};
IDXGISwapChain* activeChain{};
std::atomic<ID3D12CommandQueue*> commandQueue{};
std::recursive_mutex drawing;
HWND window{};WNDPROC previousProcedure{};
std::atomic<int> fallbackKey{};
bool backend{}, using12{};
std::map<fs::path,ID3D11ShaderResourceView*> pictures;
// IME: the game turns the input method off for its window outside its own
// text boxes. While a menu text field is focused it is turned back on, and
// composition messages go to Windows instead of the game.
std::atomic<bool> wantIme{};
std::atomic<int> imeX{},imeY{},imeHeight{};
bool imeActive{},imeWasOff{};
void syncIme(HWND hwnd) {
    bool want=wantIme.load() && ui::isOpen();
    if(want==imeActive)return;
    if(want) {
        HIMC context=ImmGetContext(hwnd);imeWasOff=context==nullptr;
        if(context)ImmReleaseContext(hwnd,context);
        if(imeWasOff)ImmAssociateContextEx(hwnd,nullptr,IACE_DEFAULT);
    } else if(imeWasOff)ImmAssociateContext(hwnd,nullptr);
    imeActive=want;
}
void placeIme(HWND hwnd) {
    HIMC context=ImmGetContext(hwnd);if(!context)return;
    POINT at{imeX.load(),imeY.load()};
    COMPOSITIONFORM composition{CFS_FORCE_POSITION,at,{}};ImmSetCompositionWindow(context,&composition);
    CANDIDATEFORM candidate{0,CFS_EXCLUDE,at,{at.x,at.y,at.x+1,at.y+imeHeight.load()}};ImmSetCandidateWindow(context,&candidate);
    ImmReleaseContext(hwnd,context);
}
void setImeData(ImGuiContext*,ImGuiViewport*,ImGuiPlatformImeData* data) {
    imeX=int(data->InputPos.x);imeY=int(data->InputPos.y);imeHeight=int(data->InputLineHeight);
    wantIme=data->WantVisible;
}
using Present=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
using Present1=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*,UINT,UINT,DXGI_PRESENT_PARAMETERS const*);
using Resize=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT,UINT,DXGI_FORMAT,UINT);
using Resize1=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*,UINT,UINT,UINT,DXGI_FORMAT,UINT,UINT const*,IUnknown* const*);
using Execute=void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*,UINT,ID3D12CommandList* const*);
Present originalPresent{};Present1 originalPresent1{};Resize originalResize{};Resize1 originalResize1{};Execute originalExecute{};
decltype(&SetCursorPos) originalSetCursor{};decltype(&ClipCursor) originalClip{};
void clearSurfaces() {
    if(context && bridge)context->Flush();
    for(auto& surface:surfaces){release(surface.view);release(surface.resource);}surfaces.clear();
}
void clearDevice() {
    clearSurfaces();for(auto& [path,image]:pictures)release(image);pictures.clear();
    if(backend)ImGui_ImplDX11_Shutdown();backend=false;
    release(bridge);release(context);release(device);activeChain=nullptr;
}
LRESULT CALLBACK procedure(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    syncIme(hwnd);
    if(fallbackKey && w==WPARAM(fallbackKey.load()) && (msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) && native::needsFallback()) {
        if(!(l&(1ll<<30)))ui::toggle();return 0;
    }
    if(msg==WM_KEYDOWN && w==VK_F11){std::lock_guard lock(drawing);clearSurfaces();}
    bool blocked=ui::blocksInput();
    static input::Ownership keys,buttons;
    bool paired=false,forward=false;
    if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN || msg==WM_KEYUP || msg==WM_SYSKEYUP) {
        paired=true;forward=keys.forward(unsigned(w),msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN,blocked);
    }
    unsigned button=0;bool down=false;
    switch(msg) {
    case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:button=1;down=true;break;
    case WM_LBUTTONUP:button=1;break;
    case WM_RBUTTONDOWN:case WM_RBUTTONDBLCLK:button=2;down=true;break;
    case WM_RBUTTONUP:button=2;break;
    case WM_MBUTTONDOWN:case WM_MBUTTONDBLCLK:button=3;down=true;break;
    case WM_MBUTTONUP:button=3;break;
    case WM_XBUTTONDOWN:case WM_XBUTTONDBLCLK:button=3+GET_XBUTTON_WPARAM(w);down=true;break;
    case WM_XBUTTONUP:button=3+GET_XBUTTON_WPARAM(w);break;
    }
    if(button){paired=true;forward=buttons.forward(button,down,blocked);}
    // Key/button releases and focus notifications must still reach ImGui
    // while closed: otherwise an Esc held during close stays down on reopen.
    bool release=msg==WM_KEYUP || msg==WM_SYSKEYUP || (button && !down);
    if(blocked || release || msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==WM_CAPTURECHANGED) {
        // Handle input at event time: delayed keyboard processing loses Ctrl
        // state after a complete paste chord has already been released.
        std::lock_guard lock(drawing);
        bool taken=false;
        if(ui::capturesKeys()) {
            if(msg==WM_KILLFOCUS)ui::cancelKeys();
            else if(button){ui::feedKey(button==1?VK_LBUTTON:button==2?VK_RBUTTON:button==3?VK_MBUTTON:button==4?VK_XBUTTON1:VK_XBUTTON2,down);taken=down;}
            else if(paired) {
                bool pressed=msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN,extended=(l>>24)&1;
                unsigned vk=unsigned(w);
                if(vk==VK_CONTROL)vk=extended?VK_RCONTROL:VK_LCONTROL;
                else if(vk==VK_MENU)vk=extended?VK_RMENU:VK_LMENU;
                else if(vk==VK_SHIFT)vk=MapVirtualKeyW(unsigned(l>>16)&0xFF,MAPVK_VSC_TO_VK_EX)==VK_RSHIFT?VK_RSHIFT:VK_LSHIFT;
                ui::feedKey(vk,pressed);taken=pressed;
            } else taken=msg==WM_CHAR;
        }
        if(!taken && ImGui::GetCurrentContext())ImGui_ImplWin32_WndProcHandler(hwnd,msg,w,l);
    }
    if(msg==WM_SYSKEYDOWN && w==VK_F4)return CallWindowProcW(previousProcedure,hwnd,msg,w,l);
    if(paired && forward)return CallWindowProcW(previousProcedure,hwnd,msg,w,l);
    if(paired)return 0;
    if(blocked && msg>=WM_IME_SETCONTEXT && msg<=WM_IME_KEYUP) {
        if(msg==WM_IME_STARTCOMPOSITION || msg==WM_IME_COMPOSITION)placeIme(hwnd);
        return DefWindowProcW(hwnd,msg,w,l);
    }
    if(blocked && (msg==WM_IME_STARTCOMPOSITION || msg==WM_IME_ENDCOMPOSITION || msg==WM_IME_COMPOSITION)) {
        if(msg!=WM_IME_ENDCOMPOSITION)placeIme(hwnd);
        return DefWindowProcW(hwnd,msg,w,l);
    }
    if(blocked) {
        if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_ARROW));return TRUE;}
        if(msg==WM_INPUT)return DefWindowProcW(hwnd,msg,w,l);
        bool keyboard=msg>=WM_KEYFIRST && msg<=WM_KEYLAST;
        bool mouse=msg>=WM_MOUSEFIRST && msg<=WM_MOUSELAST;
        if(keyboard || mouse || msg==WM_CHAR)return 0;
    }
    return CallWindowProcW(previousProcedure,hwnd,msg,w,l);
}
void bindWindow(HWND target) {
    if(window==target || !target)return;
    if(window && previousProcedure)SetWindowLongPtrW(window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(previousProcedure));
    if(ImGui::GetCurrentContext())ImGui_ImplWin32_Shutdown();
    else {
        ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;
        io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
    }
    window=target;previousProcedure=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(procedure)));
    ImGui_ImplWin32_Init(window);
    ImGui::GetPlatformIO().Platform_SetImeDataFn=setImeData;
}
bool initialize(IDXGISwapChain* chain) {
    if(activeChain && activeChain!=chain)clearDevice();
    if(backend)return true;
    ID3D12Device* d12{};
    using12=SUCCEEDED(chain->GetDevice(IID_PPV_ARGS(&d12)));
    if(using12) {
        auto queue=commandQueue.load();
        if(!queue){release(d12);return false;}
        IUnknown* queues[]={queue};
        auto hr=D3D11On12CreateDevice(d12,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,queues,1,0,&device,&context,nullptr);
        release(d12);
        if(FAILED(hr) || FAILED(device->QueryInterface(IID_PPV_ARGS(&bridge))))return false;
    } else {
        if(FAILED(chain->GetDevice(IID_PPV_ARGS(&device))))return false;
        device->GetImmediateContext(&context);
    }
    backend=ImGui_ImplDX11_Init(device,context);
    activeChain=chain;
    if(backend)log::info("Independent renderer ready ({})",using12?"D3D12":"D3D11");
    return backend;
}
bool makeSurfaces(IDXGISwapChain* chain) {
    DXGI_SWAP_CHAIN_DESC description{};
    if(FAILED(chain->GetDesc(&description)))return false;
    unsigned count=using12?description.BufferCount:1;
    if(!count || count>16)return false;
    for(unsigned index=0;index<count;++index) {
        Buffer surface;
        if(using12) {
            ID3D12Resource* resource{};
            if(FAILED(chain->GetBuffer(index,IID_PPV_ARGS(&resource)))){clearSurfaces();return false;}
            D3D11_RESOURCE_FLAGS flags{};flags.BindFlags=D3D11_BIND_RENDER_TARGET;
            auto hr=bridge->CreateWrappedResource(resource,&flags,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT,IID_PPV_ARGS(&surface.resource));
            release(resource);
            if(FAILED(hr)){clearSurfaces();return false;}
        } else if(FAILED(chain->GetBuffer(index,IID_PPV_ARGS(&surface.resource))))return false;
        if(FAILED(device->CreateRenderTargetView(surface.resource,nullptr,&surface.view))) {release(surface.resource);clearSurfaces();return false;}
        surfaces.push_back(surface);
    }
    return true;
}
void frame(IDXGISwapChain* chain) {
    static thread_local HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    (void)com;
    std::lock_guard lock(drawing);
    DXGI_SWAP_CHAIN_DESC desc{};
    if(FAILED(chain->GetDesc(&desc)) || !IsWindow(desc.OutputWindow))return;
    bindWindow(desc.OutputWindow);
    static ULONGLONG lastSettingsRead{};
    if(GetTickCount64()-lastSettingsRead>1000){Preferences p;p.load(directory()/L"config"/L"menu.json");fallbackKey=p.fallbackKey;lastSettingsRead=GetTickCount64();}
    if(!ui::needsFrame()){clearSurfaces();return;}
    if(!initialize(chain)){ui::abort();log::warn("Renderer unavailable; input capture released");return;}
    if(surfaces.empty() && !makeSurfaces(chain)){ui::abort();return;}
    unsigned index=0;
    if(using12) {
        IDXGISwapChain3* version3{};
        if(FAILED(chain->QueryInterface(IID_PPV_ARGS(&version3)))){ui::abort();return;}
        index=version3->GetCurrentBackBufferIndex();release(version3);
    }
    if(index>=surfaces.size())return;
    // Letters are made for the GUI scale in use: every font pixel is a whole
    // number of screen pixels. Made again only when that or the texts change.
    RECT client{};GetClientRect(window,&client);
    int scale=ui::guiScale(float(client.bottom-client.top)),pixels=9*scale;
    bool chinese=i18n::locale()=="zh_CN";
    static int fontPixels{};static bool fontChinese{};
    if(fontChinese!=chinese){fontChinese=chinese;fontPixels=-1;}
    if(glyphsDirty && GetTickCount64()-lastGlyphBuild>250)fontPixels=-1;
    if(fontPixels!=pixels) {
        ImGui_ImplDX11_InvalidateDeviceObjects();
        auto& io=ImGui::GetIO();io.Fonts->Clear();
        wchar_t system[MAX_PATH]{};GetWindowsDirectoryW(system,MAX_PATH);
        auto folder=fs::path(system)/L"Fonts";
        auto add=[&](wchar_t const* file,float size,ImFontConfig& options,ImWchar const* ranges) {
            if(!fs::is_regular_file(folder/file))return false;
            auto path=utf8((folder/file).wstring());
            return io.Fonts->AddFontFromFileTTF(path.c_str(),size,&options,ranges)!=nullptr;
        };
        bool blocky=false;
        smaller=nullptr;
        for(int slot:{0,1}) {
            int size=scale-slot;
            auto* font=size>0?addPixelFont(slot,size,chinese):nullptr;
            if(!font){pixelFonts[slot].rects.clear();continue;}
            if(slot)smaller=font;else blocky=true;
            if(extraChars.empty())continue;   // else: what neither the game nor the bitmap fonts have
            ImFontConfig options;options.OversampleH=options.OversampleV=1;options.PixelSnapH=options.MergeMode=true;
            for(auto file:{L"meiryo.ttc",L"msyh.ttc",L"msjh.ttc",L"malgun.ttf",L"seguisym.ttf",L"Nirmala.ttc",L"ebrima.ttf"})add(file,float(9*size),options,extraRanges());
        }
        if(!blocky)for(int role:{0,1,2}) {
            ImFontConfig options;options.OversampleH=3;options.OversampleV=2;options.PixelSnapH=false;
            float size=float(role==1?std::round(pixels*1.42f):pixels);
            auto loaded=add(role?L"segoeuib.ttf":L"segoeui.ttf",size,options,nullptr);
            options.MergeMode=loaded;
            if(!add(L"meiryo.ttc",size,options,glyphRanges(io)) && !loaded)io.Fonts->AddFontDefault();
            options.MergeMode=true;
            add(L"msyh.ttc",size,options,glyphRanges(io));
            // Fallbacks for characters the Japanese and Chinese fonts lack
            // (Hangul, Traditional-only Hanzi, symbols).
            if(!extraChars.empty()) {
                options.OversampleH=2;options.OversampleV=1;
                for(auto file:{L"msjh.ttc",L"malgun.ttf",L"seguisym.ttf",L"Nirmala.ttc",L"ebrima.ttf"})add(file,size,options,extraRanges());
            }
        }
        io.Fonts->Build();fontPixels=pixels;
        if(blocky)for(int slot:{0,1})paintPixelFont(slot);
        knownGlyphs.assign(0x10000,false);
        if(!io.Fonts->Fonts.empty())for(unsigned c=0;c<0x10000;++c)knownGlyphs[c]=io.Fonts->Fonts[0]->FindGlyphNoFallback(ImWchar(c))!=nullptr;
        glyphsDirty=false;lastGlyphBuild=GetTickCount64();
    }
    ImGui_ImplDX11_NewFrame();
    // Win32 already displays the native pointer. Drawing an additional
    // ImGui cursor here produces two overlapping pointers in the game.
    ImGui::GetIO().MouseDrawCursor=false;
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    auto size=ImGui::GetIO().DisplaySize;
    ui::draw(size.x,size.y);
    ImGui::Render();
    if(!ui::isOpen()) {
        auto& io=ImGui::GetIO();
        io.ClearEventsQueue();io.ClearInputKeys();io.ClearInputMouse();
        ImGui::SetWindowFocus(nullptr);
    }
    auto& surface=surfaces[index];
    if(using12)bridge->AcquireWrappedResources(&surface.resource,1);
    ID3D11RenderTargetView* savedTarget{};ID3D11DepthStencilView* savedDepth{};
    context->OMGetRenderTargets(1,&savedTarget,&savedDepth);
    context->OMSetRenderTargets(1,&surface.view,nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    context->OMSetRenderTargets(1,&savedTarget,savedDepth);release(savedTarget);release(savedDepth);
    if(using12){bridge->ReleaseWrappedResources(&surface.resource,1);context->Flush();}
    native::setOverlayAvailable(true);
}
HRESULT STDMETHODCALLTYPE present(IDXGISwapChain* chain,UINT sync,UINT flags) {
    if(!(flags&DXGI_PRESENT_TEST))try{frame(chain);}catch(...){ui::abort();}
    return originalPresent(chain,sync,flags);
}
HRESULT STDMETHODCALLTYPE present1(IDXGISwapChain1* chain,UINT sync,UINT flags,DXGI_PRESENT_PARAMETERS const* params) {
    if(!(flags&DXGI_PRESENT_TEST))try{frame(chain);}catch(...){ui::abort();}
    return originalPresent1(chain,sync,flags,params);
}
HRESULT STDMETHODCALLTYPE resize(IDXGISwapChain* chain,UINT count,UINT w,UINT h,DXGI_FORMAT format,UINT flags) {
    {std::lock_guard lock(drawing);clearSurfaces();}return originalResize(chain,count,w,h,format,flags);
}
HRESULT STDMETHODCALLTYPE resize1(IDXGISwapChain3* chain,UINT count,UINT w,UINT h,DXGI_FORMAT format,UINT flags,UINT const* masks,IUnknown* const* queues) {
    {std::lock_guard lock(drawing);clearSurfaces();}return originalResize1(chain,count,w,h,format,flags,masks,queues);
}
void STDMETHODCALLTYPE execute(ID3D12CommandQueue* queue,UINT count,ID3D12CommandList* const* lists) {
    if(!commandQueue.load() && queue->GetDesc().Type==D3D12_COMMAND_LIST_TYPE_DIRECT) {
        queue->AddRef();ID3D12CommandQueue* expected{};if(!commandQueue.compare_exchange_strong(expected,queue))queue->Release();
    }
    originalExecute(queue,count,lists);
}
BOOL WINAPI cursor(int x,int y){return ui::blocksInput()?TRUE:originalSetCursor(x,y);}
BOOL WINAPI clip(RECT const* rect){return originalClip(ui::blocksInput()?nullptr:rect);}
LRESULT CALLBACK dummyProcedure(HWND hwnd,UINT msg,WPARAM w,LPARAM l){return DefWindowProcW(hwnd,msg,w,l);}
}
void forget(fs::path const& path) {
    std::lock_guard lock(drawing);
    if(auto it=pictures.find(path);it!=pictures.end()){release(it->second);pictures.erase(it);}
}
void* smallFont() { return smaller; }
void noteText(std::string_view text) {
    if(knownGlyphs.empty())return;
    auto const* p=reinterpret_cast<unsigned char const*>(text.data());auto const* end=p+text.size();
    while(p<end) {
        unsigned c=*p;
        if(c<0x80){++p;continue;}
        int length=c>=0xF0?4:c>=0xE0?3:c>=0xC0?2:1;
        if(end-p<length)break;
        if(length==2)c=((c&0x1F)<<6)|(p[1]&0x3F);
        else if(length==3)c=((c&0x0F)<<12)|((p[1]&0x3F)<<6)|(p[2]&0x3F);
        else c=0x10000;  // outside the 16-bit glyph table
        p+=length;
        if(c<0x10000 && c>=0x20 && !knownGlyphs[c] && !requestedGlyphs[c]) {
            requestedGlyphs[c]=true;extraChars.push_back(ImWchar(c));glyphsDirty=true;
        }
    }
}
void* image(fs::path const& path) {
    if(!device || path.empty())return nullptr;
    if(auto it=pictures.find(path);it!=pictures.end())return it->second;
    ID3D11ShaderResourceView* view{};
    IWICImagingFactory* factory{};IWICBitmapDecoder* decoder{};IWICBitmapFrameDecode* source{};IWICFormatConverter* converter{};
    if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))) {
        if(SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder)) && SUCCEEDED(decoder->GetFrame(0,&source)) && SUCCEEDED(factory->CreateFormatConverter(&converter))) {
            UINT width{},height{};source->GetSize(&width,&height);
            if(width && height && width<=2048 && height<=2048 && SUCCEEDED(converter->Initialize(source,GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))) {
                std::vector<unsigned char> pixels(std::size_t(width)*height*4);
                if(SUCCEEDED(converter->CopyPixels(nullptr,width*4,UINT(pixels.size()),pixels.data()))) {
                    D3D11_TEXTURE2D_DESC description{};description.Width=width;description.Height=height;description.MipLevels=description.ArraySize=1;description.Format=DXGI_FORMAT_R8G8B8A8_UNORM;description.SampleDesc.Count=1;description.Usage=D3D11_USAGE_IMMUTABLE;description.BindFlags=D3D11_BIND_SHADER_RESOURCE;
                    D3D11_SUBRESOURCE_DATA initial{pixels.data(),width*4,0};ID3D11Texture2D* texture{};
                    if(SUCCEEDED(device->CreateTexture2D(&description,&initial,&texture))){device->CreateShaderResourceView(texture,nullptr,&view);release(texture);}
                }
            }
        }
    }
    release(converter);release(source);release(decoder);release(factory);pictures[path]=view;return view;
}
#ifdef BE_PREVIEW
void previewFrame(void* chain) { frame(static_cast<IDXGISwapChain*>(chain)); }
void previewResize() {std::lock_guard lock(drawing);clearSurfaces();}
void previewKey(int key){procedure(window,WM_KEYDOWN,WPARAM(key),0);procedure(window,WM_KEYUP,WPARAM(key),0);}
void previewMessage(UINT message,WPARAM w,LPARAM l){procedure(window,message,w,l);}
#endif
bool install() {
    auto status=MH_Initialize();if(status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED)return false;
    WNDCLASSW cls{};cls.lpfnWndProc=dummyProcedure;cls.hInstance=module;cls.lpszClassName=L"ModMenuGraphicsProbe";RegisterClassW(&cls);
    HWND dummy=CreateWindowW(cls.lpszClassName,L"",WS_POPUP,0,0,32,32,nullptr,nullptr,module,nullptr);
    if(!dummy)return false;
    ID3D12Device* d12{};ID3D12CommandQueue* queue{};IDXGIFactory4* factory{};IDXGISwapChain1* chain{};IDXGISwapChain3* chain3{};
    bool ok=false;std::vector<void*> created;
    auto attach=[&](void* target,void* detour,void** original) {
        if(MH_CreateHook(target,detour,original)!=MH_OK)return false;
        created.push_back(target);return true;
    };
    if(SUCCEEDED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d12))) && SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        D3D12_COMMAND_QUEUE_DESC q{};q.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
        if(SUCCEEDED(d12->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)))) {
            DXGI_SWAP_CHAIN_DESC1 d{};d.Width=d.Height=32;d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.BufferCount=2;d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
            if(SUCCEEDED(factory->CreateSwapChainForHwnd(queue,dummy,&d,nullptr,nullptr,&chain)) && SUCCEEDED(chain->QueryInterface(IID_PPV_ARGS(&chain3)))) {
                auto methods=*reinterpret_cast<void***>(chain3);auto queues=*reinterpret_cast<void***>(queue);
                ok=attach(methods[8],(void*)present,(void**)&originalPresent) && attach(methods[13],(void*)resize,(void**)&originalResize) && attach(queues[10],(void*)execute,(void**)&originalExecute);
                if(ok){attach(methods[22],(void*)present1,(void**)&originalPresent1);attach(methods[39],(void*)resize1,(void**)&originalResize1);}
            }
        }
    }
    if(ok) {
        auto user=GetModuleHandleW(L"user32.dll");
        attach((void*)GetProcAddress(user,"SetCursorPos"),(void*)cursor,(void**)&originalSetCursor);
        attach((void*)GetProcAddress(user,"ClipCursor"),(void*)clip,(void**)&originalClip);
        for(auto target:created)if(MH_EnableHook(target)!=MH_OK){ok=false;break;}
    }
    if(!ok)for(auto target:created){MH_DisableHook(target);MH_RemoveHook(target);}
    release(chain3);release(chain);release(factory);release(queue);release(d12);DestroyWindow(dummy);
    if(ok)native::setOverlayAvailable(true);
    return ok;
}
}
