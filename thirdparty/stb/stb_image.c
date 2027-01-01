// The one translation unit holding stb_image's and stb_image_write's code (the headers are included elsewhere for
// their declarations only). JPEG and PNG are all the native program reads or writes with them; the target defines
// STBI_NO_STDIO and STBI_WRITE_NO_STDIO for every user (thirdparty/CMakeLists.txt).
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
