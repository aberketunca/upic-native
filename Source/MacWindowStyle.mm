#import <Cocoa/Cocoa.h>
#include "MacWindowStyle.h"

// Makes the system title bar transparent so it takes the window colour, and uses the
// dark appearance so the title and traffic lights stay readable.
void upicStyleMacWindow(void* nsViewHandle, float r, float g, float b)
{
    NSView* view = (__bridge NSView*) nsViewHandle;
    NSWindow* window = view.window;
    if (window == nil) return;

    window.titlebarAppearsTransparent = YES;
    window.backgroundColor = [NSColor colorWithSRGBRed:r green:g blue:b alpha:1.0];
    window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
}
