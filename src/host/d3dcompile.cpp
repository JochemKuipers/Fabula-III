// The distro vkd3d-utils D3DCompile entry point crashes on this host. Compile HLSL through vkd3d-shader instead.
#ifndef _WIN32
#include <windows.h>
#include <d3dcompiler.h>
#include <vkd3d_shader.h>

#include <atomic>
#include <cstring>
#include <vector>

namespace {
struct Blob final : ID3DBlob {
  std::atomic<ULONG> refs{1};
  std::vector<uint8_t> data;
  explicit Blob(size_t n) : data(n) {}
  HRESULT QueryInterface(REFIID, void** out) override {
    if (!out) return E_POINTER;
    *out = this;
    AddRef();
    return S_OK;
  }
  ULONG AddRef() override { return ++refs; }
  ULONG Release() override {
    ULONG n = --refs;
    if (!n) delete this;
    return n;
  }
  void* GetBufferPointer() override { return data.data(); }
  SIZE_T GetBufferSize() override { return data.size(); }
};

Blob* MakeBlob(const void* p, size_t n) {
  auto* b = new Blob(n);
  if (n && p) memcpy(b->data.data(), p, n);
  return b;
}
}  // namespace

extern "C" HRESULT WINAPI D3DCreateBlob(SIZE_T size, ID3DBlob** blob) {
  if (!blob) return E_POINTER;
  *blob = new Blob(size);
  return S_OK;
}

extern "C" HRESULT WINAPI D3DCompile(const void* data, SIZE_T size, const char* filename, const D3D_SHADER_MACRO*,
                                     ID3DInclude*, const char* entry, const char* profile, UINT, UINT, ID3DBlob** shader,
                                     ID3DBlob** errors) {
  if (shader) *shader = nullptr;
  if (errors) *errors = nullptr;
  if (!data || !profile) return E_INVALIDARG;

  vkd3d_shader_hlsl_source_info hlsl{};
  hlsl.type = VKD3D_SHADER_STRUCTURE_TYPE_HLSL_SOURCE_INFO;
  hlsl.entry_point = entry;
  hlsl.profile = profile;

  vkd3d_shader_compile_info info{};
  info.type = VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO;
  info.next = &hlsl;
  info.source.code = data;
  info.source.size = size;
  info.source_type = VKD3D_SHADER_SOURCE_HLSL;
  info.target_type = VKD3D_SHADER_TARGET_DXBC_TPF;
  info.log_level = VKD3D_SHADER_LOG_WARNING;
  info.source_name = filename;

  vkd3d_shader_code out{};
  char* messages = nullptr;
  int rc = vkd3d_shader_compile(&info, &out, &messages);
  if (messages && errors) *errors = MakeBlob(messages, strlen(messages) + 1);
  if (messages) vkd3d_shader_free_messages(messages);
  if (rc < 0) return E_FAIL;
  if (shader) *shader = MakeBlob(out.code, out.size);
  vkd3d_shader_free_shader_code(&out);
  return S_OK;
}
#endif
