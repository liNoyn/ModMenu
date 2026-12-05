// Converts downloaded icons (PNG, JPEG, GIF, WebP, SVG) to a small PNG that
// the overlay can load. SVG is drawn with Direct2D's SVG renderer.
#include "ModMenu/App.h"
#include <d2d1_3.h>
#include <shlwapi.h>
#include <wincodec.h>

namespace be::assets {
namespace {
template<class T> struct Ref {
    T* p{};
    ~Ref() { if (p) p->Release(); }
    T** put() { if (p) { p->Release(); p = nullptr; } return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};
bool looksLikeSvg(std::string const& bytes) {
    auto head = lower(bytes.substr(0, 1024));
    return head.find("<svg") != std::string::npos;
}
// Draws the SVG into a side x side premultiplied bitmap, centred and fitted.
bool renderSvg(IWICImagingFactory* wic, std::string const& svg, unsigned side, Ref<IWICBitmap>& out) {
    Ref<ID2D1Factory> d2d;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.put()))) return false;
    Ref<IWICBitmap> bitmap;
    if (FAILED(wic->CreateBitmap(side, side, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, bitmap.put()))) return false;
    auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    Ref<ID2D1RenderTarget> target;
    if (FAILED(d2d->CreateWicBitmapRenderTarget(bitmap.p, props, target.put()))) return false;
    Ref<ID2D1DeviceContext5> context;
    if (FAILED(target->QueryInterface(IID_PPV_ARGS(context.put())))) return false;  // needs Windows 10 1703+
    Ref<IStream> stream;
    stream.p = SHCreateMemStream(reinterpret_cast<BYTE const*>(svg.data()), UINT(svg.size()));
    if (!stream) return false;
    Ref<ID2D1SvgDocument> document;
    if (FAILED(context->CreateSvgDocument(stream.p, D2D1::SizeF(float(side), float(side)), document.put()))) return false;
    Ref<ID2D1SvgElement> root;
    document->GetRoot(root.put());
    if (!root) return false;
    // Scale the drawing to the bitmap: keep (or derive) the viewBox and make
    // the root fill the viewport, whatever width/height the file declares.
    if (!root->IsAttributeSpecified(L"viewBox")) {
        D2D1_SVG_LENGTH width{}, height{};
        if (SUCCEEDED(root->GetAttributeValue(L"width", D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH, &width, sizeof(width))) && SUCCEEDED(root->GetAttributeValue(L"height", D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH, &height, sizeof(height)))
            && width.units == D2D1_SVG_LENGTH_UNITS_NUMBER && height.units == D2D1_SVG_LENGTH_UNITS_NUMBER && width.value > 0 && height.value > 0) {
            D2D1_SVG_VIEWBOX box{0, 0, width.value, height.value};
            root->SetAttributeValue(L"viewBox", D2D1_SVG_ATTRIBUTE_POD_TYPE_VIEWBOX, &box, sizeof(box));
        }
    }
    D2D1_SVG_LENGTH full{100, D2D1_SVG_LENGTH_UNITS_PERCENTAGE};
    root->SetAttributeValue(L"width", D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH, &full, sizeof(full));
    root->SetAttributeValue(L"height", D2D1_SVG_ATTRIBUTE_POD_TYPE_LENGTH, &full, sizeof(full));
    target->BeginDraw();
    target->Clear(D2D1::ColorF(0, 0, 0, 0));
    context->DrawSvgDocument(document.p);
    if (FAILED(target->EndDraw())) return false;
    out.p = bitmap.p;
    bitmap.p = nullptr;
    return true;
}
}

bool normalizeImage(std::string const& bytes, fs::path const& destination, unsigned maxSide) {
    if (bytes.empty() || maxSide == 0) return false;
    auto com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool ok = false;
    {
        Ref<IWICImagingFactory> wic;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put())))) {
            Ref<IWICBitmapSource> source;
            Ref<IWICStream> memory;
            Ref<IWICBitmapDecoder> decoder;
            Ref<IWICBitmapFrameDecode> frame;
            Ref<IWICBitmap> drawn;
            if (SUCCEEDED(wic->CreateStream(memory.put()))
                && SUCCEEDED(memory->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(bytes.data())), DWORD(bytes.size())))
                && SUCCEEDED(wic->CreateDecoderFromStream(memory.p, nullptr, WICDecodeMetadataCacheOnLoad, decoder.put()))
                && SUCCEEDED(decoder->GetFrame(0, frame.put()))) {
                frame.p->AddRef();
                source.p = frame.p;
            } else if (looksLikeSvg(bytes) && renderSvg(wic.p, bytes, maxSide, drawn)) {
                drawn.p->AddRef();
                source.p = drawn.p;
            }
            UINT width{}, height{};
            if (source && SUCCEEDED(source->GetSize(&width, &height)) && width && height && width <= 8192 && height <= 8192) {
                Ref<IWICBitmapScaler> scaler;
                IWICBitmapSource* current = source.p;
                if (width > maxSide || height > maxSide) {
                    double k = double(maxSide) / std::max(width, height);
                    UINT w = std::max(1u, UINT(width * k + .5)), h = std::max(1u, UINT(height * k + .5));
                    if (SUCCEEDED(wic->CreateBitmapScaler(scaler.put())) && SUCCEEDED(scaler->Initialize(source.p, w, h, WICBitmapInterpolationModeHighQualityCubic)))
                        current = scaler.p;
                }
                auto temp = destination;
                temp += L".part";
                std::error_code ec;
                fs::create_directories(destination.parent_path(), ec);
                {
                    // Every reference to the file stream is released at the end
                    // of this block, before the file is moved into place.
                    Ref<IWICFormatConverter> converter;
                    Ref<IWICStream> file;
                    Ref<IWICBitmapEncoder> encoder;
                    Ref<IWICBitmapFrameEncode> output;
                    auto format = GUID_WICPixelFormat32bppBGRA;
                    ok = SUCCEEDED(wic->CreateFormatConverter(converter.put()))
                        && SUCCEEDED(converter->Initialize(current, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))
                        && SUCCEEDED(wic->CreateStream(file.put()))
                        && SUCCEEDED(file->InitializeFromFilename(temp.c_str(), GENERIC_WRITE))
                        && SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put()))
                        && SUCCEEDED(encoder->Initialize(file.p, WICBitmapEncoderNoCache))
                        && SUCCEEDED(encoder->CreateNewFrame(output.put(), nullptr))
                        && SUCCEEDED(output->Initialize(nullptr))
                        && SUCCEEDED(converter->GetSize(&width, &height))
                        && SUCCEEDED(output->SetSize(width, height))
                        && SUCCEEDED(output->SetPixelFormat(&format))
                        && SUCCEEDED(output->WriteSource(converter.p, nullptr))
                        && SUCCEEDED(output->Commit())
                        && SUCCEEDED(encoder->Commit());
                }
                if (ok) ok = MoveFileExW(temp.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
                if (!ok) DeleteFileW(temp.c_str());
            }
        }
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return ok;
}
}
