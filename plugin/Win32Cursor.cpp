#include "MouseCursor.hpp"

#include <windows.h>

namespace ambience {

MouseCursor::~MouseCursor()
{
  if (m_invisible) ShowCursor(TRUE);
}

void MouseCursor::hide(uintptr_t window)
{
  if (!window || m_invisible) return;
  ShowCursor(FALSE);
  m_invisible = 1;
}

void MouseCursor::show(uintptr_t window)
{
  if (!window || !m_invisible) return;
  ShowCursor(TRUE);
  m_invisible = 0;
}

void MouseCursor::warp(uintptr_t window, int x, int y)
{
  if (!window) return;
  POINT p = {x, y};
  ClientToScreen(reinterpret_cast<HWND>(window), &p);
  SetCursorPos(p.x, p.y);
}

}
