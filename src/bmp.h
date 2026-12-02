#ifndef BMP_H
#define BMP_H

#include <stdint.h>

typedef uint16_t ubyte2;
typedef uint32_t ubyte4;
typedef uint64_t ubyte8;

typedef int16_t byte2;
typedef int32_t byte4;
typedef int64_t byte8;

#pragma pack(push, 1)
typedef struct file_header {
    ubyte2 sig;
    ubyte4 file_size;
    ubyte4 offset;
} FileHeader;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct info_header {
    ubyte4 header_size;
    byte4  width;
    byte4  height;
    ubyte2 channels;
    ubyte2 color_depth;
    ubyte4 compression;
    ubyte4 image_size;
} InfoHeader;
#pragma pack(pop)

#endif /* BMP_H */
