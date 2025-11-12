/*
 * stb_image_aug.cpp
 *
 * Single STB implementation for the whole project (nclgl.lib)
 * DO NOT duplicate these anywhere else.
 *
 * This file contains both:
 * - stb_image.h (with HDR support via stbi_loadf)
 * - stb_image_write.h (for SOIL's stbi_write_bmp, stbi_write_tga, etc.)
 *
 * This prevents LNK2005/LNK1169 (duplicate symbols) and LNK2019 (unresolved externals).
 */

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION   // Provide implementation for stbi_write_* functions
#define STBI_MSC_SECURE_CRT               // Avoid MSVC secure function warnings
// DO NOT define STBI_NO_HDR - we need HDR support (stbi_loadf)

#include "stb_image.h"
#include "stb_image_write.h"

// [COMPATIBILITY] Provide obsolete stbi_hdr_load_rgbe for SOIL compatibility
// Modern stb_image uses stbi_loadf instead, but SOIL headers may still declare this
#ifdef __cplusplus
extern "C" {
#endif

// Stub implementation: redirect to stbi_loadf and convert float to RGBE (not actually used in SOIL.c)
// SOIL.c already uses stbi_loadf directly, but the symbol is required for linking
unsigned char* stbi_hdr_load_rgbe(char const* filename, int* x, int* y, int* comp, int req_comp) {
    // This function is obsolete and should not be called
    // SOIL.c already uses stbi_loadf instead (see line 205)
    // This is just a stub to satisfy the linker
    (void)filename; (void)x; (void)y; (void)comp; (void)req_comp;
    return NULL;  // Return NULL to indicate failure if accidentally called
}

// FILE* version for completeness
unsigned char* stbi_hdr_load_rgbe_file(FILE* f, int* x, int* y, int* comp, int req_comp) {
    (void)f; (void)x; (void)y; (void)comp; (void)req_comp;
    return NULL;
}

#ifdef __cplusplus
}
#endif
