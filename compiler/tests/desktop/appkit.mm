#import <AppKit/AppKit.h>
#import <dispatch/dispatch.h>
#include <cstdlib>
#include <initializer_list>

// This file is linked only to the hidden input fixture. Its own NSWindow
// receives local keyboard events without activating any other application.
static void deliver() {
    NSWindow* target = nil;
    NSWindow* mirror = nil;
    for (NSWindow* window in NSApp.windows) {
        if (![window.title hasPrefix:@"Hapanta input "])
            continue;
        if ([window.title hasSuffix:@" mirror"])
            mirror = window;
        else
            target = window;
    }
    bool words = [target.title hasSuffix:@" words"];
    bool wrap = [target.title hasSuffix:@" wrap"];
    bool order = [target.title hasSuffix:@" order"];
    bool reader = [target.title hasSuffix:@" reader"];
    bool rows = [target.title hasSuffix:@" rows"];
    bool single = rows || reader || order || wrap || words || [target.title hasSuffix:@" serial"];
    if (!target || (!single && !mirror) || target.contentView.accessibilityChildren.count == 0) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 50 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
          deliver();
        });
        return;
    }
    if (single) {
        auto view = target.contentView;
        auto mouse = [&](int x, int y, int count) {
            auto point = [view convertPoint:NSMakePoint(x, y) toView:nil];
            for (auto type : {NSEventTypeLeftMouseDown, NSEventTypeLeftMouseUp}) {
                auto click = [NSEvent mouseEventWithType:type
                                                location:point
                                           modifierFlags:0
                                               timestamp:NSProcessInfo.processInfo.systemUptime
                                            windowNumber:target.windowNumber
                                                 context:nil
                                             eventNumber:1
                                              clickCount:count
                                                pressure:1.0];
                if (type == NSEventTypeLeftMouseDown)
                    [view mouseDown:click];
                else
                    [view mouseUp:click];
            }
        };
        auto send = [&](NSString* word, unsigned short code, NSEventModifierFlags flags) {
            auto event = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                          location:NSZeroPoint
                                     modifierFlags:flags
                                         timestamp:NSProcessInfo.processInfo.systemUptime
                                      windowNumber:target.windowNumber
                                           context:nil
                                        characters:word
                       charactersIgnoringModifiers:word
                                         isARepeat:NO
                                           keyCode:code];
            [view keyDown:event];
        };
        if (reader) {
            bool draft = false, masked = false, fixed = false, slider = false, progress = false;
            id editor = nil;
            for (id child in view.accessibilityChildren) {
                auto name = [child accessibilityLabel];
                if ([name isEqualToString:@"Draft"]) {
                    draft = [child accessibilityNumberOfCharacters] == 15 &&
                            NSEqualRanges([child accessibilitySelectedTextRange], NSMakeRange(15, 0)) &&
                            NSEqualRanges([child accessibilityRangeForLine:1], NSMakeRange(11, 4)) &&
                            [child accessibilityLineForIndex:11] == 1 &&
                            [[child accessibilityStringForRange:NSMakeRange(2, 2)] isEqual:@"👋"] &&
                            [[child accessibilityStringForRange:NSMakeRange(5, 4)] isEqual:@"Rīga"];
                    NSRange hand = NSMakeRange(2, 2);
                    NSRect frame = [child accessibilityFrameForRange:hand];
                    NSPoint middle = NSMakePoint(NSMidX(frame), NSMidY(frame));
                    id<NSTextInputClient> input = (id<NSTextInputClient>)view;
                    NSRange actual = NSMakeRange(NSNotFound, 0);
                    NSRect first = [input firstRectForCharacterRange:hand actualRange:&actual];
                    draft = draft && !NSIsEmptyRect(frame) &&
                            NSEqualRanges([child accessibilityRangeForPosition:middle], hand) &&
                            NSEqualRanges(actual, hand) && NSPointInRect(middle, first) &&
                            [input characterIndexForPoint:middle] == 2 &&
                            NSIsEmptyRect([child accessibilityFrameForRange:NSMakeRange(99, 1)]);
                    editor = child;
                }
                if ([name isEqualToString:@"Private"])
                    masked = [[child accessibilitySubrole] isEqual:NSAccessibilitySecureTextFieldSubrole] &&
                             ![child accessibilityValue] && ![child accessibilitySelectedText] &&
                             ![child accessibilityStringForRange:NSMakeRange(0, 1)] &&
                             NSIsEmptyRect([child accessibilityFrameForRange:NSMakeRange(0, 1)]) &&
                             [child accessibilityNumberOfCharacters] == 0;
                if ([name isEqualToString:@"Fixed"])
                    fixed = [[child accessibilityValue] isEqual:@"Probe"];
                if ([name isEqualToString:@"Volume"]) {
                    slider = [[child accessibilityMinValue] isEqual:@0] &&
                             [[child accessibilityMaxValue] isEqual:@10] &&
                             [[child accessibilityValue] isEqual:@2];
                    [child setAccessibilityValue:@5];
                    [child setAccessibilityValue:@11];
                    [child setAccessibilityValue:@4.5];
                }
                if ([name isEqualToString:@"Loaded"])
                    progress = [[child accessibilityValue] isEqual:@30] &&
                               [[child accessibilityMaxValue] isEqual:@100] &&
                               ![child isAccessibilitySelectorAllowed:@selector(setAccessibilityValue:)];
            }
            if (!draft || !masked || !fixed || !slider || !progress)
                std::exit(17);
            [editor setAccessibilitySelectedTextRange:NSMakeRange(5, 4)];
            // Neither a split combining sequence nor a split surrogate
            // pair may replace the word selection.
            [editor setAccessibilitySelectedTextRange:NSMakeRange(1, 0)];
            [editor setAccessibilitySelectedTextRange:NSMakeRange(3, 0)];
            send(@"x", 7, 0);
        } else if (rows) {
            bool found = false;
            for (id child in view.accessibilityChildren)
                if ([[child accessibilityLabel] isEqual:@"Orders"])
                    found = [[child accessibilityValue] isEqual:@"13 / 16 · Order 113"];
            if (!found)
                std::exit(19);
            send(@"\uf701", 125, 0);
            send(@"\uf701", 125, 0);
            [target setContentSize:NSMakeSize(350, 160)];
            send(@"\uf72d", 121, 0);
        } else if (order) {
            mouse(275, 60, 1);
            send(@"\uf702", 123, NSEventModifierFlagShift);
            send(@"x", 7, 0);
            send(@"\uf72b", 119, 0);
            send(@"\uf702", 123, NSEventModifierFlagShift);
            send(@"y", 16, 0);
        } else if (wrap) {
            send(@"\uf729", 115, NSEventModifierFlagControl);
            send(@"\uf72b", 119, 0);
            send(@"\uf729", 115, NSEventModifierFlagShift);
            send(@"x", 7, 0);
        } else if (words) {
            send(@"\x7f", 51, NSEventModifierFlagOption);
            mouse(44, 62, 1);
            mouse(44, 62, 2);
            send(@"x", 7, 0);
            mouse(44, 84, 1);
            mouse(44, 84, 2);
            mouse(44, 84, 3);
            send(@"y", 16, 0);
        } else {
            mouse(128, 34, 1);
            send(@"j", 38, NSEventModifierFlagCommand);
            send(@"\r", 36, 0);
        }
        [target performClose:nil];
        return;
    }
    for (NSWindow* owner in @[ target, mirror ]) {
        NSImage* icon = owner.miniwindowImage;
        if (!icon || icon.size.width != 2 || icon.size.height != 2)
            std::exit(16);
    }
    bool draft = false, active = false, submit = false;
    for (id child in target.contentView.accessibilityChildren) {
        NSString* label = [child accessibilityLabel];
        NSString* role = [child accessibilityRole];
        draft |= [label isEqualToString:@"Draft"] && [role isEqualToString:NSAccessibilityTextFieldRole] &&
                 [[child accessibilityValue] isEqual:@"Ae\u0301"] &&
                 [child accessibilityNumberOfCharacters] == 3 &&
                 NSEqualRanges([child accessibilitySelectedTextRange], NSMakeRange(3, 0)) &&
                 NSEqualRanges([child accessibilityRangeForIndex:2], NSMakeRange(1, 2)) &&
                 [[child accessibilityStringForRange:NSMakeRange(1, 2)] isEqual:@"e\u0301"];
        active |= [label isEqualToString:@"Active"] && [role isEqualToString:NSAccessibilityCheckBoxRole] &&
                  ![[child accessibilityValue] boolValue];
        submit |= [label isEqualToString:@"Save"] && [role isEqualToString:NSAccessibilityButtonRole] &&
                  [child isAccessibilityEnabled];
    }
    if (!draft || !active || !submit)
        std::exit(12);
    // AppKit identifies ranges by UTF-16 offsets. Replacing the composed
    // e must leave the preceding A and the next Backspace intact.
    auto input = (id<NSTextInputClient>)target.contentView;
    if (!NSEqualRanges([input selectedRange], NSMakeRange(3, 0)))
        std::exit(13);
    [input setMarkedText:@"\u03b2" selectedRange:NSMakeRange(1, 0) replacementRange:NSMakeRange(1, 2)];
    auto sample = [input attributedSubstringForProposedRange:NSMakeRange(0, 2) actualRange:nullptr];
    if (!NSEqualRanges([input markedRange], NSMakeRange(1, 1)) ||
        !NSEqualRanges([input selectedRange], NSMakeRange(2, 0)) ||
        ![sample.string isEqualToString:@"A\u03b2"])
        std::exit(14);
    [input insertText:@"e\u0301" replacementRange:NSMakeRange(NSNotFound, 0)];
    if ([input hasMarkedText])
        std::exit(15);
    [mirror performClose:nil];
    [mirror performClose:nil];
    [target setContentSize:NSMakeSize(382, 440)];
    struct Stroke {
        unichar symbol;
        unsigned short code;
        NSEventModifierFlags modifiers = 0;
    };
    const Stroke keys[] = {{NSDeleteCharacter, 51},
                           {'p', 35},
                           {'z', 6, NSEventModifierFlagCommand},
                           {'x', 7},
                           {'z', 6, NSEventModifierFlagCommand},
                           {'z', 6, NSEventModifierFlagCommand | NSEventModifierFlagShift},
                           {' ', 49},
                           {'a', 0},
                           {'b', 11},
                           {NSDeleteCharacter, 51, NSEventModifierFlagOption},
                           {NSDeleteCharacter, 51},
                           {NSTabCharacter, 48},
                           {NSUpArrowFunctionKey, 126},
                           {NSHomeFunctionKey, 115},
                           {NSEndFunctionKey, 119, NSEventModifierFlagShift},
                           {'z', 6},
                           {NSTabCharacter, 48},
                           {NSRightArrowFunctionKey, 124},
                           {NSTabCharacter, 48},
                           {' ', 49},
                           {NSTabCharacter, 48},
                           {NSCarriageReturnCharacter, 36},
                           {NSDownArrowFunctionKey, 125},
                           {' ', 49},
                           {NSTabCharacter, 48},
                           {NSCarriageReturnCharacter, 36}};
    for (auto& key : keys) {
        auto word = [NSString stringWithCharacters:&key.symbol length:1];
        auto event = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                      location:NSZeroPoint
                                 modifierFlags:key.modifiers
                                     timestamp:NSProcessInfo.processInfo.systemUptime
                                  windowNumber:target.windowNumber
                                       context:nil
                                    characters:word
                   charactersIgnoringModifiers:word
                                     isARepeat:NO
                                       keyCode:key.code];
        [target.firstResponder keyDown:event];
    }
}
__attribute__((constructor)) static void registerEvents() {
    dispatch_async(dispatch_get_main_queue(), ^{
      deliver();
    });
}
