#include "MouseCursor.hpp"

#import <Cocoa/Cocoa.h>

namespace ambience {

MouseCursor::~MouseCursor()
{
  if (m_invisible) [NSCursor unhide];
}

void MouseCursor::hide(uintptr_t window)
{
  if (!window || m_invisible) return;
  [NSCursor hide];
  m_invisible = 1;
}

void MouseCursor::show(uintptr_t window)
{
  if (!window || !m_invisible) return;
  [NSCursor unhide];
  m_invisible = 0;
}

void MouseCursor::warp(uintptr_t window, int x, int y)
{
  if (!window) return;
  @autoreleasepool {
    NSView* view = (__bridge NSView*)reinterpret_cast<void*>(window);
    NSWindow* host = view.window;
    if (!host) return;
    const CGFloat scale = host.backingScaleFactor;
    NSPoint local = NSMakePoint(x / scale, y / scale);
    if (!view.isFlipped) local.y = view.bounds.size.height - local.y;
    const NSPoint inWindow = [view convertPoint:local toView:nil];
    const NSRect onScreen = [host convertRectToScreen:NSMakeRect(inWindow.x, inWindow.y, 0, 0)];
    const CGFloat top = NSMaxY([NSScreen screens].firstObject.frame);
    CGWarpMouseCursorPosition(CGPointMake(onScreen.origin.x, top - onScreen.origin.y));
    CGAssociateMouseAndMouseCursorPosition(true);
  }
}

}
