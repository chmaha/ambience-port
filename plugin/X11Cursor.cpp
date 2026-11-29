#include "MouseCursor.hpp"

#include <X11/Xlib.h>

namespace ambience {

MouseCursor::~MouseCursor()
{
  if (!m_display) return;
  Display* dpy = static_cast<Display*>(m_display);
  if (m_invisible) XFreeCursor(dpy, m_invisible);
  XCloseDisplay(dpy);
}

bool MouseCursor::open()
{
  if (m_display) return true;
  Display* dpy = XOpenDisplay(nullptr);
  if (!dpy) return false;

  static const char empty[8] = {};
  XColor black{};
  const Pixmap bitmap = XCreateBitmapFromData(dpy, DefaultRootWindow(dpy), empty, 8, 8);
  m_invisible = XCreatePixmapCursor(dpy, bitmap, bitmap, &black, &black, 0, 0);
  XFreePixmap(dpy, bitmap);
  m_display = dpy;
  return true;
}

void MouseCursor::hide(uintptr_t window)
{
  if (!window || !open()) return;
  Display* dpy = static_cast<Display*>(m_display);
  XDefineCursor(dpy, static_cast<Window>(window), m_invisible);
  XFlush(dpy);
}

void MouseCursor::show(uintptr_t window)
{
  if (!window || !m_display) return;
  Display* dpy = static_cast<Display*>(m_display);
  XUndefineCursor(dpy, static_cast<Window>(window));
  XFlush(dpy);
}

void MouseCursor::warp(uintptr_t window, int x, int y)
{
  if (!window || !open()) return;
  Display* dpy = static_cast<Display*>(m_display);
  XWarpPointer(dpy, 0, static_cast<Window>(window), 0, 0, 0, 0, x, y);
  XFlush(dpy);
}

}
