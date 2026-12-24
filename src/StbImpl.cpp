// The one place stb_image's implementation is compiled. Files are read through SDL, so stdio is not needed.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include <stb_image.h>
