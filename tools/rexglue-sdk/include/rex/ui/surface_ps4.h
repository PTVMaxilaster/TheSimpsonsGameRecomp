#pragma once
#include <rex/ui/surface.h>

namespace rex::ui {

// Platform surface descriptor only. It must not be advertised to Vulkan until a
// real Orbis WSI/VideoOut presentation implementation replaces the old headless stub.
class PS4DisplaySurface final : public Surface {
 public:
  PS4DisplaySurface(uint32_t width, uint32_t height) : width_(width), height_(height) {}
  TypeIndex GetType() const override { return kTypeIndex_PS4Display; }

 protected:
  bool GetSizeImpl(uint32_t& width_out, uint32_t& height_out) const override {
    width_out = width_;
    height_out = height_;
    return true;
  }

 private:
  uint32_t width_;
  uint32_t height_;
};

}  // namespace rex::ui
