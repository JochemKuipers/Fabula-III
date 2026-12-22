// Linux: FSR/XeSS and the suspend profiler stay off. The renderer already falls back when Init returns false.
#ifndef _WIN32
#include "../gpu/upscaler.h"
#include <windows.h>

namespace nx::up {
bool Init(ID3D11Device*, ID3D11DeviceContext*, int, uint32_t, uint32_t, uint32_t, uint32_t) { return false; }
ID3D11Texture2D* InColor() { return nullptr; }
ID3D11Texture2D* InDepth() { return nullptr; }
ID3D11Texture2D* InMotion() { return nullptr; }
ID3D11Texture2D* Output() { return nullptr; }
bool Run(float, float, bool, float) { return false; }
const char* Name() { return "none"; }
}  // namespace nx::up

namespace nx {
void SprofStartForThread(HANDLE, const char*) {}
void SprofStartForThisThread() {}
}  // namespace nx
#endif
