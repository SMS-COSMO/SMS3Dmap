#pragma once
// LZMA SDK 26.06 纯 C 解码器的轻量封装（.lzma / LZMA_ALONE 格式）
// 只依赖 LzmaDec.c，可在 Windows / Android / Emscripten / iOS 上直接编译。
// 压缩端可用 Python: lzma.compress(data, format=lzma.FORMAT_ALONE)
#include <cstdint>
#include <cstdlib>
#include <vector>
#include "LzmaDec.h"

namespace lzma {

inline void* lzma_alloc(ISzAllocPtr, size_t size){ return std::malloc(size); }
inline void lzma_free(ISzAllocPtr, void* p){ std::free(p); }

inline const ISzAlloc& allocator(){
    static const ISzAlloc a={lzma_alloc,lzma_free};
    return a;
}

/// .lzma（LZMA_ALONE）：5 字节属性 + 8 字节小端原始大小 + 压缩数据
inline bool decompress_alone(const uint8_t* src,size_t srcLen,std::vector<uint8_t>& out){
    if(!src||srcLen<13)return false;
    uint64_t size=0;
    for(int i=0;i<8;i++)size|=uint64_t(src[5+i])<<(8*i);
    if(size==UINT64_MAX||size>size_t(1)<<31)return false;
    out.resize(size_t(size));
    SizeT destLen=out.size();
    SizeT srcLen2=srcLen-13;
    ELzmaStatus status=ELzmaStatus(-1);
    SRes res=LzmaDecode(out.data(),&destLen,src+13,&srcLen2,src,5,
        LZMA_FINISH_END,&status,&allocator());
    return res==SZ_OK&&destLen==out.size();
}

/// 判断一段数据是否像 .lzma 头（属性首字节通常 < 225）
inline bool looks_like_alone(const uint8_t* src,size_t srcLen){
    return src&&srcLen>=13&&src[0]<225;
}

} // namespace lzma
