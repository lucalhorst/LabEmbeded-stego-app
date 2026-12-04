#ifndef BMP_H
#define BMP_H

#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>

#pragma pack(push, 1)
typedef struct file_header {
    uint16_t sig;
    uint32_t file_size;
    uint16_t hidden_sig;
    uint8_t  k;
    uint8_t  _;
    uint32_t offset;
} FileHeader;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct info_header {
    uint32_t header_size;
    int32_t  width;
    int32_t  height;
    uint16_t planes;
    uint16_t color_depth;
    uint32_t compression;
    uint32_t image_size;
    int32_t  x_ppm;
    int32_t  y_ppm;
    uint32_t colors_used;
    uint32_t colors_important;
} InfoHeader;
#pragma pack(pop)

typedef struct bmp_file {
    int        fd;
    FileHeader file_header;
    InfoHeader info_header;
    uint32_t   stride;
} BMPFile;

int open_bmp_file(const char *path, bool read_only, BMPFile **file);
int close_bmp_file(BMPFile *file);
int print_ansi_image(BMPFile *file);

// reads the raw pixel data from the file
// int read_image_raw(BMPFile *file, uint8_t *buf, uint32_t size);
// int write_image_raw(BMPFile *file, uint8_t *buf, uint32_t size);

// buf must be size file->info_header.width*file->info_header.height*3
// pixel layout
//  r=buf[(x*3)   + (y*file->info_header.width)];
//  g=buf[(x*3+1) + (y*file->info_header.width)];
//  b=buf[(x*3+2) + (y*file->info_header.width)];
int read_image(BMPFile *file, uint8_t *buf);
int write_image(BMPFile *file, uint8_t *buf);

#endif /* BMP_H */
