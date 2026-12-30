#import <AppKit/AppKit.h>
#import <dispatch/dispatch.h>
#include <cstdlib>

// Linked only into the hidden desktop starter test. Ask the real content view
// to draw, without a screen capture, synthetic system input or a dock icon.
static void checkPaint(NSView* view) {
    auto bounds = view.bounds;
    auto image = [view bitmapImageRepForCachingDisplayInRect:bounds];
    if (!image || image.pixelsWide < 2 || image.pixelsHigh < 2)
        std::exit(20);
    [view cacheDisplayInRect:bounds toBitmapImageRep:image];
    auto background = [image colorAtX:1 y:1];
    if (!background)
        std::exit(21);
    for (NSInteger y = 8; y < image.pixelsHigh; y += 16)
        for (NSInteger x = 8; x < image.pixelsWide; x += 16) {
            auto color = [image colorAtX:x y:y];
            if (color && ![background isEqual:color])
                return;
        }
    std::exit(22);
}

static void driveStarter() {
    static int stage = 0;
    for (NSWindow* window in NSApp.windows) {
        if (![window.title isEqualToString:@"Workspace"])
            continue;
        auto view = window.contentView;
        auto element = [&](NSString* label) -> id {
            for (id child in view.accessibilityChildren)
                if ([[child accessibilityLabel] isEqualToString:label])
                    return child;
            return nil;
        };
        if (stage == 0 && element(@"Customize appearance")) {
            checkPaint(view);
            if (![element(@"Customize appearance") accessibilityPerformPress])
                std::exit(23);
            ++stage;
        } else if (stage == 1 && element(@"Restore defaults")) {
            [window setContentSize:NSMakeSize(560, 700)];
            ++stage;
        } else if (stage == 2 && view.bounds.size.width <= 561 && element(@"Home")) {
            checkPaint(view);
            if (element(@"Customize appearance") || ![element(@"Home") accessibilityPerformPress])
                std::exit(24);
            ++stage;
        } else if (stage == 3 && element(@"Customize appearance")) {
            if (element(@"Restore defaults"))
                std::exit(25);
            checkPaint(view);
            [window performClose:nil];
            return;
        }
        break;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 50 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      driveStarter();
    });
}

__attribute__((constructor)) static void registerStarter() {
    dispatch_async(dispatch_get_main_queue(), ^{
      driveStarter();
    });
}
