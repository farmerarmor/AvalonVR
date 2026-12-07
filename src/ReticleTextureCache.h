#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstdint>
namespace reticlecache {
struct Header {uint32_t magic=0x52425641,version=1,width{},height{},format{},pitch{},bytes{};float x{},y{},w{},h{};};
inline unsigned BlockBytes(DXGI_FORMAT format){switch(format){case DXGI_FORMAT_BC1_TYPELESS:case DXGI_FORMAT_BC1_UNORM:case DXGI_FORMAT_BC1_UNORM_SRGB:case DXGI_FORMAT_BC4_TYPELESS:case DXGI_FORMAT_BC4_UNORM:case DXGI_FORMAT_BC4_SNORM:return 8;
 case DXGI_FORMAT_BC2_TYPELESS:case DXGI_FORMAT_BC2_UNORM:case DXGI_FORMAT_BC2_UNORM_SRGB:case DXGI_FORMAT_BC3_TYPELESS:case DXGI_FORMAT_BC3_UNORM:case DXGI_FORMAT_BC3_UNORM_SRGB:case DXGI_FORMAT_BC5_TYPELESS:case DXGI_FORMAT_BC5_UNORM:case DXGI_FORMAT_BC5_SNORM:case DXGI_FORMAT_BC6H_TYPELESS:case DXGI_FORMAT_BC6H_UF16:case DXGI_FORMAT_BC6H_SF16:case DXGI_FORMAT_BC7_TYPELESS:case DXGI_FORMAT_BC7_UNORM:case DXGI_FORMAT_BC7_UNORM_SRGB:return 16;default:return 0;}}
inline bool Valid(const Header& h){if(h.magic!=0x52425641||h.version!=1||!h.width||!h.height||h.width>1024||h.height>1024||!h.pitch||h.pitch>16384||!h.bytes||h.bytes>16*1024*1024)return false;
 auto format=DXGI_FORMAT(h.format);unsigned block=BlockBytes(format);bool rgba=format==DXGI_FORMAT_R8G8B8A8_TYPELESS||format==DXGI_FORMAT_R8G8B8A8_UNORM||format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||format==DXGI_FORMAT_B8G8R8A8_TYPELESS||format==DXGI_FORMAT_B8G8R8A8_UNORM||format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
 if(!block&&!rgba)return false;unsigned rows=block?(h.height+3)/4:h.height,minPitch=block?((h.width+3)/4)*block:h.width*4;
 return h.pitch>=minPitch&&h.bytes==uint64_t(h.pitch)*rows&&h.x>=0&&h.y>=0&&h.w>0&&h.h>0&&h.x+h.w<=h.width+.01f&&h.y+h.h<=h.height+.01f;}
inline bool Save(ID3D11Texture2D* texture,const std::filesystem::path& path,float x,float y,float w,float h){if(!texture)return false;
 Microsoft::WRL::ComPtr<ID3D11Device> device;Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;texture->GetDevice(&device);device->GetImmediateContext(&context);D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);
 if(desc.Width>1024||desc.Height>1024||desc.ArraySize!=1||desc.SampleDesc.Count!=1)return false;desc.MipLevels=1;desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=desc.MiscFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;if(FAILED(device->CreateTexture2D(&desc,nullptr,&staging)))return false;context->CopySubresourceRegion(staging.Get(),0,0,0,0,texture,0,nullptr);
 D3D11_MAPPED_SUBRESOURCE map{};if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map)))return false;Header header;header.width=desc.Width;header.height=desc.Height;header.format=desc.Format;unsigned block=BlockBytes(desc.Format),rows=block?(desc.Height+3)/4:desc.Height;header.pitch=block?((desc.Width+3)/4)*block:desc.Width*4;header.bytes=header.pitch*rows;header.x=x;header.y=y;header.w=w;header.h=h;
 bool okay=Valid(header)&&map.RowPitch>=header.pitch;if(okay){std::ofstream file(path,std::ios::binary|std::ios::trunc);file.write((const char*)&header,sizeof(header));for(unsigned row=0;row<rows;++row)file.write((const char*)map.pData+row*map.RowPitch,header.pitch);okay=bool(file);}context->Unmap(staging.Get(),0);return okay;
}
inline bool Load(ID3D11Device* device,const std::filesystem::path& path,Microsoft::WRL::ComPtr<ID3D11Texture2D>& texture,Header& header){std::ifstream file(path,std::ios::binary);Header next{};if(!file.read((char*)&next,sizeof(next))||!Valid(next))return false;std::vector<uint8_t> bytes(next.bytes);if(!file.read((char*)bytes.data(),bytes.size()))return false;
 D3D11_TEXTURE2D_DESC desc{};desc.Width=next.width;desc.Height=next.height;desc.MipLevels=desc.ArraySize=1;desc.Format=DXGI_FORMAT(next.format);desc.SampleDesc.Count=1;desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;D3D11_SUBRESOURCE_DATA data{bytes.data(),next.pitch,0};
 Microsoft::WRL::ComPtr<ID3D11Texture2D> candidate;if(FAILED(device->CreateTexture2D(&desc,&data,&candidate)))return false;texture=candidate;header=next;return true;
}
}
