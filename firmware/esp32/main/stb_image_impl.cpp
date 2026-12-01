#include "esp_heap_caps.h"

namespace {
void* image_alloc(size_t size) {
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void* image_realloc(void* memory, size_t size) {
    return heap_caps_realloc(memory, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void image_free(void* memory) {
    heap_caps_free(memory);
}
}

#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_BMP
#define STBI_NO_TGA
#define STBI_NO_PSD
#define STBI_NO_GIF
#define STBI_NO_PNM
#define STBI_MALLOC(size) image_alloc(size)
#define STBI_REALLOC(memory, size) image_realloc(memory, size)
#define STBI_FREE(memory) image_free(memory)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
