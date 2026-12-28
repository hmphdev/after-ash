#pragma once
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "math.hpp"

namespace aa {

struct Image {
  int w = 0, h = 0;
  std::vector<uint8_t> rgba; /* row-major, top-left origin, 4 bytes/px */
  Image() = default;
  Image(int w_, int h_, uint8_t r=0, uint8_t g=0, uint8_t b=0, uint8_t a=255) { resize(w_,h_,r,g,b,a); }
  void resize(int w_, int h_, uint8_t r=0, uint8_t g=0, uint8_t b=0, uint8_t a=255){
    w=w_; h=h_; rgba.assign((size_t)w*h*4, 0);
    for(size_t i=0;i<(size_t)w*h;i++){ rgba[i*4]=r; rgba[i*4+1]=g; rgba[i*4+2]=b; rgba[i*4+3]=a; }
  }
  bool empty() const { return w<=0 || h<=0 || rgba.empty(); }
  uint8_t* px(int x,int y){ return &rgba[((size_t)y*w+x)*4]; }
  const uint8_t* px(int x,int y) const { return &rgba[((size_t)y*w+x)*4]; }
  void set(int x,int y,uint8_t r,uint8_t g,uint8_t b,uint8_t a=255){
    if(x<0||y<0||x>=w||y>=h) return; uint8_t* p=px(x,y); p[0]=r;p[1]=g;p[2]=b;p[3]=a;
  }
  void blend(int x,int y,uint8_t r,uint8_t g,uint8_t b,float alpha){
    if(x<0||y<0||x>=w||y>=h) return; uint8_t* p=px(x,y);
    p[0]=(uint8_t)clampf(p[0]+(r-p[0])*alpha,0,255);
    p[1]=(uint8_t)clampf(p[1]+(g-p[1])*alpha,0,255);
    p[2]=(uint8_t)clampf(p[2]+(b-p[2])*alpha,0,255);
  }
};

/* PNG encoder: stored (uncompressed) DEFLATE blocks — valid PNG, no zlib
   dependency, deterministic output. Compression is irrelevant for shot checks. */
inline uint32_t pngCrc32(const uint8_t* data, size_t len){
  static uint32_t table[256]; static bool init=false;
  if(!init){
    for(uint32_t n=0;n<256;n++){ uint32_t c=n; for(int k=0;k<8;k++) c = (c&1)?(0xedb88320u^(c>>1)):(c>>1); table[n]=c; }
    init=true;
  }
  uint32_t c=0xffffffffu;
  for(size_t i=0;i<len;i++) c = table[(c^data[i])&0xff] ^ (c>>8);
  return c^0xffffffffu;
}
inline void pngWriteU32(std::vector<uint8_t>& out, uint32_t v){
  out.push_back((v>>24)&255); out.push_back((v>>16)&255); out.push_back((v>>8)&255); out.push_back(v&255);
}
inline void pngChunk(std::vector<uint8_t>& out, const char type[4], const std::vector<uint8_t>& data){
  pngWriteU32(out, (uint32_t)data.size());
  size_t crcStart = out.size();
  out.insert(out.end(), type, type+4);
  out.insert(out.end(), data.begin(), data.end());
  uint32_t crc = pngCrc32(&out[crcStart], 4+data.size());
  pngWriteU32(out, crc);
}
inline bool savePNG(const Image& img, const char* path){
  if(img.empty()) return false;
  std::vector<uint8_t> raw;
  raw.reserve((size_t)(img.w*4+1)*img.h);
  for(int y=0;y<img.h;y++){
    raw.push_back(0); /* filter: none */
    const uint8_t* row = &img.rgba[(size_t)y*img.w*4];
    raw.insert(raw.end(), row, row+(size_t)img.w*4);
  }
  /* zlib stream with stored blocks */
  std::vector<uint8_t> z;
  z.push_back(0x78); z.push_back(0x01);
  size_t off=0;
  while(off<raw.size()){
    size_t block = std::min<size_t>(65535, raw.size()-off);
    bool last = (off+block>=raw.size());
    z.push_back(last?1:0);
    z.push_back(block&255); z.push_back((block>>8)&255);
    uint16_t nlen = (uint16_t)~(uint16_t)block;
    z.push_back(nlen&255); z.push_back((nlen>>8)&255);
    z.insert(z.end(), raw.begin()+off, raw.begin()+off+block);
    off+=block;
  }
  if(raw.empty()){ z.push_back(1); z.push_back(0); z.push_back(0); z.push_back(255); z.push_back(255); }
  uint32_t adlerA=1, adlerB=0;
  for(uint8_t b: raw){ adlerA=(adlerA+b)%65521; adlerB=(adlerB+adlerA)%65521; }
  pngWriteU32(z, (adlerB<<16)|adlerA);
  std::vector<uint8_t> png = {137,80,78,71,13,10,26,10};
  std::vector<uint8_t> ihdr;
  pngWriteU32(ihdr,(uint32_t)img.w); pngWriteU32(ihdr,(uint32_t)img.h);
  ihdr.insert(ihdr.end(), {8,6,0,0,0});
  pngChunk(png,"IHDR",ihdr);
  pngChunk(png,"IDAT",z);
  pngChunk(png,"IEND",{});
  FILE* f = std::fopen(path,"wb");
  if(!f) return false;
  bool ok = std::fwrite(png.data(),1,png.size(),f)==png.size();
  std::fclose(f);
  return ok;
}

} // namespace aa
