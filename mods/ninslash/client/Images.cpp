#include "Renderer.h"
#include <wincodec.h>

namespace ninslash {
namespace {
HRESULT OpenWic(IWICImagingFactory **out)
{
    return CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(out));
}

std::filesystem::path AtlasRoot()
{
    using namespace ninslash::assets;
    std::array<wchar_t,32768> module{};
    DWORD length = GetModuleFileNameW(nullptr,module.data(),DWORD(module.size()));
    auto dir = std::filesystem::path(std::wstring(module.data(),length)).parent_path();
    std::error_code ec;
    for(auto candidate : {dir,dir.parent_path(),dir.parent_path().parent_path(),
                          std::filesystem::current_path()}) {
        if(std::filesystem::exists(AtlasPath(candidate,Atlas::Tee),ec) &&
           std::filesystem::exists(AtlasPath(candidate,Atlas::Game),ec))
            return candidate;
    }
    return {};
}
}

HRESULT Renderer::LoadAssets()
{
    using namespace ninslash::assets;
    const auto root = AtlasRoot();
    if(root.empty()) {
        error = "Missing resources/tee/tee.png or resources/game/ninslash.png";
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    resourceRoot=root/"resources";
    HRESULT hr = LoadTexture(AtlasPath(root,Atlas::Tee),teeSkin);
    if(SUCCEEDED(hr)) hr = LoadTexture(AtlasPath(root,Atlas::Game),gameAtlas);
    if(FAILED(hr)) error = "Could not decode the packed sprite atlases.";
    return hr;
}

HRESULT Renderer::LoadTexture(const std::filesystem::path &path, Texture &out)
{
    ComPtr<IWICImagingFactory> wic;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    HRESULT hr = OpenWic(&wic);
    if(SUCCEEDED(hr)) hr = wic->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,
                                                         WICDecodeMetadataCacheOnLoad,&decoder);
    if(SUCCEEDED(hr)) hr = decoder->GetFrame(0,&frame);
    if(SUCCEEDED(hr)) hr = wic->CreateFormatConverter(&converter);
    if(SUCCEEDED(hr)) hr = converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppPRGBA,
        WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom);
    UINT w=0,h=0;
    if(SUCCEEDED(hr)) hr = converter->GetSize(&w,&h);
    if(FAILED(hr)) return hr;
    if(!w || !h || w>8192 || h>8192) return E_INVALIDARG;
    std::vector<uint8_t> pixels(size_t(w)*h*4);
    hr = converter->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data());
    if(FAILED(hr)) return hr;
    return UploadTexture(w,h,DXGI_FORMAT_R8G8B8A8_UNORM,pixels.data(),w*4,out);
}

HRESULT Renderer::UploadTexture(UINT w, UINT h, DXGI_FORMAT format, const uint8_t *data,
                                UINT stride, Texture &out)
{
    const bool mipmaps = format == DXGI_FORMAT_R8G8B8A8_UNORM;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = w;
    td.Height = h;
    td.MipLevels = mipmaps ? 4 : 1;
    td.ArraySize = 1;
    td.Format = format;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if(mipmaps) {
        td.BindFlags |= D3D11_BIND_RENDER_TARGET;
        td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    }
    ComPtr<ID3D11Texture2D> image;
    HRESULT hr = dev->CreateTexture2D(&td,nullptr,&image);
    if(FAILED(hr)) return hr;
    ctx->UpdateSubresource(image.Get(),0,nullptr,data,stride,0);
    hr = dev->CreateShaderResourceView(image.Get(),nullptr,&out.srv);
    if(FAILED(hr)) return hr;
    if(mipmaps) ctx->GenerateMips(out.srv.Get());
    out.width = int(w);
    out.height = int(h);
    return S_OK;
}

// Only reads this game's rendered image. It works with a hidden window,
// including on the CPU/WARP driver, without capturing or focusing the desktop.
HRESULT Renderer::SaveFrame(const std::filesystem::path &path)
{
    Resolve();
    D3D11_TEXTURE2D_DESC td{};
    backbuffer->GetDesc(&td);
    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = td.MiscFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> copy;
    HRESULT hr = dev->CreateTexture2D(&td,nullptr,&copy);
    if(FAILED(hr)) return hr;
    ctx->CopyResource(copy.Get(),backbuffer.Get());

    std::vector<uint8_t> bgr(size_t(width)*height*3);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    hr = ctx->Map(copy.Get(),0,D3D11_MAP_READ,0,&mapped);
    if(FAILED(hr)) return hr;
    for(int y=0; y<height; ++y) {
        auto *src = static_cast<const uint8_t*>(mapped.pData) + size_t(y)*mapped.RowPitch;
        auto *dst = bgr.data() + size_t(y)*width*3;
        for(int x=0; x<width; ++x) {
            dst[3*x] = src[4*x+2];
            dst[3*x+1] = src[4*x+1];
            dst[3*x+2] = src[4*x];
        }
    }
    ctx->Unmap(copy.Get(),0);

    ComPtr<IWICImagingFactory> wic;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    hr = OpenWic(&wic);
    if(SUCCEEDED(hr)) hr = wic->CreateStream(&stream);
    if(SUCCEEDED(hr)) hr = stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE);
    if(SUCCEEDED(hr)) hr = wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);
    if(SUCCEEDED(hr)) hr = encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);
    if(SUCCEEDED(hr)) hr = encoder->CreateNewFrame(&frame,nullptr);
    if(SUCCEEDED(hr)) hr = frame->Initialize(nullptr);
    if(SUCCEEDED(hr)) hr = frame->SetSize(width,height);
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    if(SUCCEEDED(hr)) hr = frame->SetPixelFormat(&format);
    if(SUCCEEDED(hr) && !IsEqualGUID(format,GUID_WICPixelFormat24bppBGR))
        return WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
    if(SUCCEEDED(hr)) hr = frame->WritePixels(height,width*3,UINT(bgr.size()),bgr.data());
    if(SUCCEEDED(hr)) hr = frame->Commit();
    if(SUCCEEDED(hr)) hr = encoder->Commit();
    return hr;
}

} // namespace ninslash
