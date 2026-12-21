// stb_image 的唯一实现单元。
// 其他文件只 include 头文件，绝不能重复定义 STB_IMAGE_IMPLEMENTATION，
// 否则会出现重复符号的链接错误。
#define STB_IMAGE_IMPLEMENTATION

// 只编译项目实际用到的格式，减少体积和编译时间：
// 场景纹理是 JPG，油灯玻璃/火焰的透明贴图是 PNG。
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG

#include "stb_image.h"
