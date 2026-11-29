#pragma once

#include <cstdint>

namespace ambience {

class MouseCursor {
public:
  MouseCursor() = default;
  ~MouseCursor();
  MouseCursor(const MouseCursor&) = delete;
  MouseCursor& operator=(const MouseCursor&) = delete;

  void hide(uintptr_t window);
  void show(uintptr_t window);
  void warp(uintptr_t window, int x, int y);

private:
  bool open();
  void* m_display = nullptr;
  unsigned long m_invisible = 0;
};

}
