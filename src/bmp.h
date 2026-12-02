#ifndef BMP_H
#define BMP_H

#include <stdint.h>

#pragma pack(push, 1)
typedef struct file_header {
    uint16_t sig;
    uint32_t file_size;
    uint32_t offset;
} FileHeader;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct info_header {
    uint32_t header_size;
    int32_t  width;
    int32_t  height;
    uint16_t channels;
    uint16_t color_depth;
    uint32_t compression;
    uint32_t image_size;
    int32_t  x_ppm;
    int32_t  y_ppm;
    uint32_t colors_used;
    uint32_t colors_important;
} InfoHeader;
#pragma pack(pop)

#endif /* BMP_H */
