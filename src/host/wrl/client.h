#pragma once
#include <windows.h>
#include <unknwn.h>
#include <memory>

namespace Microsoft::WRL {
template <typename T>
class ComPtr {
 public:
  ComPtr() = default;
  ComPtr(std::nullptr_t) {}
  ComPtr(const ComPtr& o) : p_(o.p_) { if (p_) p_->AddRef(); }
  ComPtr(ComPtr&& o) noexcept : p_(o.p_) { o.p_ = nullptr; }
  ~ComPtr() { Reset(); }
  ComPtr& operator=(const ComPtr& o) {
    if (this != std::addressof(o)) { Reset(); p_ = o.p_; if (p_) p_->AddRef(); }
    return *this;
  }
  ComPtr& operator=(ComPtr&& o) noexcept {
    if (this != std::addressof(o)) { Reset(); p_ = o.p_; o.p_ = nullptr; }
    return *this;
  }
  ComPtr& operator=(std::nullptr_t) { Reset(); return *this; }
  T* Get() const { return p_; }
  T* operator->() const { return p_; }
  explicit operator bool() const { return p_ != nullptr; }
  bool operator==(std::nullptr_t) const { return p_ == nullptr; }
  bool operator!=(std::nullptr_t) const { return p_ != nullptr; }
  T** GetAddressOf() { Reset(); return &p_; }
  T** operator&() { return GetAddressOf(); }
  void Reset() { if (T* p = p_) { p_ = nullptr; p->Release(); } }
  void Attach(T* p) { Reset(); p_ = p; }
  T* Detach() { T* p = p_; p_ = nullptr; return p; }
  template <typename U>
  HRESULT As(ComPtr<U>* out) const {
    if (!p_ || !out) return E_POINTER;
    return p_->QueryInterface(__uuidof(U), reinterpret_cast<void**>(out->GetAddressOf()));
  }
  template <typename U>
  HRESULT As(U** out) const {
    if (!out) return E_POINTER;
    ComPtr<U> tmp;
    HRESULT hr = As(std::addressof(tmp));
    *out = tmp.Detach();
    return hr;
  }
 private:
  T* p_ = nullptr;
};
}  // namespace Microsoft::WRL
