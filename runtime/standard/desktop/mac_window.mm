#include "standard/desktop/surface.hpp"
#import <AppKit/AppKit.h>
#include <pthread.h>
#include <cmath>
#include <cstring>

namespace hd = hap::rt::lib::ui::display;
namespace {
NSString* stringOf(const std::string& value) {
    return [[NSString alloc] initWithBytes:value.data() length:value.size() encoding:NSUTF8StringEncoding];
}
NSFont* faceOf(const hd::Face& face) {
    if (face.family == "serif" || face.family == "mono") {
        NSString* family = face.family == "mono" ? (face.bold ? @"Menlo-Bold" : @"Menlo-Regular")
                                                 : (face.bold ? @"Georgia-Bold" : @"Georgia");
        if (NSFont* result = [NSFont fontWithName:family size:face.size])
            return result;
    }
    return [NSFont systemFontOfSize:face.size weight:face.bold ? NSFontWeightSemibold : NSFontWeightRegular];
}
NSColor* colorOf(hd::Color c) {
    return [NSColor colorWithSRGBRed:((c >> 16) & 255) / 255.0
                               green:((c >> 8) & 255) / 255.0
                                blue:(c & 255) / 255.0
                               alpha:1];
}
NSRect rectOf(hd::Rect r) {
    return NSMakeRect(r.x, r.y, r.w, r.h);
}
std::string keyName(NSEvent* event) {
    NSString* value = event.charactersIgnoringModifiers;
    if (value.length != 1)
        return {};
    auto c = [value characterAtIndex:0];
    switch (c) {
    case NSBackspaceCharacter:
    case NSDeleteCharacter:
        return "Backspace";
    case NSDeleteFunctionKey:
        return "Delete";
    case NSTabCharacter:
    case NSBackTabCharacter:
        return "Tab";
    case NSCarriageReturnCharacter:
    case NSEnterCharacter:
        return "Enter";
    case 27:
        return "Escape";
    case 32:
        return "Space";
    case NSLeftArrowFunctionKey:
        return "Left";
    case NSRightArrowFunctionKey:
        return "Right";
    case NSDownArrowFunctionKey:
        return "Down";
    case NSUpArrowFunctionKey:
        return "Up";
    case NSHomeFunctionKey:
        return "Home";
    case NSEndFunctionKey:
        return "End";
    case NSPageUpFunctionKey:
        return "PageUp";
    case NSPageDownFunctionKey:
        return "PageDown";
    default:
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
        if (c >= 33 && c < 127)
            return std::string(1, char(c));
        return {};
    }
}

const hd::Element* focusedEditor(const hd::Device* device) {
    if (device)
        for (auto& item : device->elements)
            if (item.editor && item.focused)
                return &item;
    return nullptr;
}
// AppKit indexes UTF-16 code units. The host keeps UTF-8 byte positions
// at grapheme boundaries, and does not expose a password to either API.
NSRange textRange(const hd::Element& item, size_t first, size_t last) {
    return NSMakeRange(stringOf(item.value.substr(0, first)).length,
                       stringOf(item.value.substr(first, last - first)).length);
}
NSRange selectedRangeOf(const hd::Element* item) {
    if (!item || !item->ranges)
        return NSMakeRange(NSNotFound, 0);
    return textRange(*item, std::min(item->anchor, item->caret), std::max(item->anchor, item->caret));
}
bool validRange(NSRange range, NSUInteger size) {
    return range.location <= size && range.length <= size - range.location;
}
bool byteRange(const hd::Element& item, NSRange range, hd::Input& input) {
    if (!item.ranges)
        return false;
    auto original = stringOf(item.value);
    if (!validRange(range, original.length))
        return false;
    auto offset = [&](NSUInteger index) -> size_t {
        NSString* part = [original substringToIndex:index];
        auto bytes = [part lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
        // A UTF-16 position inside a surrogate pair is not an insertion point.
        return index && !bytes ? std::string::npos : bytes;
    };
    auto first = offset(range.location), last = offset(NSMaxRange(range));
    if (!item.ranges->contains(first, last))
        return false;
    input.target = item.key;
    input.kind = item.kind;
    input.ranges = item.ranges;
    input.replacement.emplace(first, last);
    return true;
}
const hd::GlyphBox* glyphAtPoint(NSView* view, const hd::Element& item, NSPoint screen) {
    if (!view.window || !item.ranges)
        return nullptr;
    auto point = [view convertPoint:[view.window convertPointFromScreen:screen] fromView:nil];
    if (!NSPointInRect(point, view.bounds))
        return nullptr;
    return item.at(int64_t(std::floor(point.x)), int64_t(std::floor(point.y)));
}
NSRect onScreen(NSView* view, hd::Rect area) {
    if (!view.window || area.w <= 0 || area.h <= 0)
        return NSZeroRect;
    return [view.window convertRectToScreen:[view convertRect:rectOf(area) toView:nil]];
}
} // namespace

// Callbacks only copy system events. Application code runs on the normal
// Hapanta stack after AppKit has finished dispatching the event.
@class HapantaElement;
@interface HapantaSurface : NSView <NSWindowDelegate, NSTextInputClient, NSMenuItemValidation> {
  @public
    std::deque<hd::Input>* inbox;
    hd::Device* device;
    std::string owner;
    std::vector<hd::Draw> drawing;
    NSMutableDictionary<NSNumber*, NSBitmapImageRep*>* images;
    NSString* marked;
    NSRange selection, replacement;
    std::string editor;
    CGFloat wheelRemainder;
    NSArray<HapantaElement*>* elements;
}
- (void)enqueue:(hd::Input)input;
- (void)updateAccessibility;
@end

// AppKit keeps references while VoiceOver traverses the window. Retain the
// element for each stable key and resolve its action against the latest view.
@interface HapantaElement : NSAccessibilityElement {
  @public
    __weak HapantaSurface* host;
    hd::Element entry;
}
@end
@implementation HapantaElement
- (BOOL)isAccessibilityElement {
    return YES;
}
- (id)accessibilityParent {
    return NSAccessibilityUnignoredAncestor(host);
}
- (NSString*)accessibilityIdentifier {
    return stringOf(entry.key);
}
- (NSString*)accessibilityLabel {
    return stringOf(entry.label);
}
- (NSString*)accessibilityHelp {
    return stringOf(entry.help);
}
- (BOOL)isAccessibilityEnabled {
    return entry.enabled;
}
- (BOOL)isAccessibilityFocused {
    return entry.focused;
}
- (NSString*)accessibilityRole {
    auto& kind = entry.kind;
    if (kind == "link")
        return NSAccessibilityLinkRole;
    if (kind == "checkBox" || kind == "switch")
        return NSAccessibilityCheckBoxRole;
    if (entry.press)
        return NSAccessibilityButtonRole;
    if (kind == "slider" || kind == "split")
        return NSAccessibilitySliderRole;
    if (kind == "counter")
        return NSAccessibilityIncrementorRole;
    if (kind == "select")
        return NSAccessibilityPopUpButtonRole;
    if (kind == "tabs")
        return NSAccessibilityTabGroupRole;
    if (kind == "segmented" || kind == "radioGroup")
        return NSAccessibilityRadioGroupRole;
    if (kind == "textArea")
        return NSAccessibilityTextAreaRole;
    if (entry.editor)
        return NSAccessibilityTextFieldRole;
    if (kind == "image" || kind == "icon" || kind == "chart")
        return NSAccessibilityImageRole;
    if (kind == "table" || kind == "grid")
        return NSAccessibilityTableRole;
    if (kind == "tree")
        return NSAccessibilityOutlineRole;
    if (kind == "progress")
        return NSAccessibilityProgressIndicatorRole;
    return NSAccessibilityStaticTextRole;
}
- (NSString*)accessibilitySubrole {
    return entry.masked ? NSAccessibilitySecureTextFieldSubrole : nil;
}
- (id)accessibilityValue {
    if (entry.masked)
        return nil;
    if (entry.kind == "switch" || entry.kind == "checkBox")
        return @(entry.checked);
    if (entry.numeric())
        return @(entry.position);
    if (!entry.value.empty() || entry.editor)
        return stringOf(entry.value);
    return entry.focusable ? nil : stringOf(entry.label);
}
- (id)accessibilityMinValue {
    return entry.numeric() ? @(entry.minimum) : nil;
}
- (id)accessibilityMaxValue {
    return entry.numeric() ? @(entry.maximum) : nil;
}
- (void)setAccessibilityValue:(id)value {
    HapantaSurface* view = host;
    if (!view || !view->inbox || ![value isKindOfClass:[NSNumber class]])
        return;
    double number = [value doubleValue];
    if (!entry.accepts(number))
        return;
    hd::Input event;
    event.type = hd::Input::access;
    event.name = "value";
    event.kind = entry.kind;
    event.target = entry.key;
    event.adjustment = int(number);
    [view enqueue:event];
}
- (NSInteger)accessibilityNumberOfCharacters {
    return entry.ranges ? NSInteger(stringOf(entry.value).length) : 0;
}
- (NSString*)accessibilityStringForRange:(NSRange)range {
    if (!entry.ranges)
        return nil;
    NSString* content = stringOf(entry.value);
    return validRange(range, content.length) ? [content substringWithRange:range] : nil;
}
- (NSRange)accessibilityRangeForIndex:(NSInteger)index {
    NSString* content = stringOf(entry.value);
    if (!entry.ranges || index < 0 || NSUInteger(index) >= content.length)
        return NSMakeRange(NSNotFound, 0);
    return [content rangeOfComposedCharacterSequenceAtIndex:NSUInteger(index)];
}
- (NSRange)accessibilityRangeForPosition:(NSPoint)point {
    auto glyph = glyphAtPoint(host, entry, point);
    return glyph ? textRange(entry, glyph->begin, glyph->end) : NSMakeRange(NSNotFound, 0);
}
- (NSRect)accessibilityFrameForRange:(NSRange)range {
    if (!entry.ranges)
        return NSZeroRect;
    auto content = stringOf(entry.value);
    if (!validRange(range, content.length))
        return NSZeroRect;
    if (!range.length && range.location == content.length) {
        HapantaSurface* view = host;
        return view && view->device && entry.focused && entry.caret == entry.value.size()
                   ? onScreen(view, view->device->insertion)
                   : NSZeroRect;
    }
    auto clusters = range.length ? [content rangeOfComposedCharacterSequencesForRange:range]
                                 : [content rangeOfComposedCharacterSequenceAtIndex:range.location];
    hd::Input query;
    if (!byteRange(entry, clusters, query))
        return NSZeroRect;
    auto [first, last] = *query.replacement;
    return onScreen(host, entry.bounds(first, last));
}
- (NSRange)accessibilityRangeForLine:(NSInteger)line {
    if (!entry.ranges || line < 0 || size_t(line) >= entry.ranges->lines.size())
        return NSMakeRange(NSNotFound, 0);
    auto& lines = entry.ranges->lines;
    auto next = size_t(line) + 1;
    return textRange(entry, lines[line], next < lines.size() ? lines[next] : entry.value.size());
}
- (NSInteger)accessibilityLineForIndex:(NSInteger)index {
    if (!entry.ranges || index < 0 || index > [self accessibilityNumberOfCharacters])
        return NSNotFound;
    auto& lines = entry.ranges->lines;
    auto it =
        std::upper_bound(lines.begin(), lines.end(), NSUInteger(index), [&](NSUInteger i, size_t start) {
            return i < stringOf(entry.value.substr(0, start)).length;
        });
    return std::max<NSInteger>(0, it - lines.begin() - 1);
}
- (NSInteger)accessibilityInsertionPointLineNumber {
    if (!entry.ranges)
        return NSNotFound;
    return [self accessibilityLineForIndex:NSInteger(stringOf(entry.value.substr(0, entry.caret)).length)];
}
- (NSRange)accessibilitySelectedTextRange {
    return selectedRangeOf(&entry);
}
- (void)setAccessibilitySelectedTextRange:(NSRange)range {
    HapantaSurface* view = host;
    hd::Input event;
    if (!view || !view->inbox || !entry.enabled || !entry.focusable || !byteRange(entry, range, event))
        return;
    event.type = hd::Input::access;
    event.name = "select";
    [view enqueue:event];
}
- (NSString*)accessibilitySelectedText {
    auto range = selectedRangeOf(&entry);
    return range.location == NSNotFound ? nil : [stringOf(entry.value) substringWithRange:range];
}
- (NSRect)accessibilityFrame {
    return onScreen(host, entry.rect);
}
- (BOOL)sendAction:(const char*)name {
    HapantaSurface* view = host;
    if (!view || !view->inbox || !entry.enabled || !entry.focusable)
        return NO;
    hd::Input event;
    event.type = hd::Input::access;
    event.name = name;
    event.target = entry.key;
    event.kind = entry.kind;
    [view enqueue:event];
    return YES;
}
- (void)setAccessibilityFocused:(BOOL)focused {
    if (focused)
        [self sendAction:"focus"];
}
- (BOOL)accessibilityPerformPress {
    return entry.press && [self sendAction:"press"];
}
- (BOOL)accessibilityPerformIncrement {
    return entry.adjustable && [self sendAction:"increment"];
}
- (BOOL)accessibilityPerformDecrement {
    return entry.adjustable && [self sendAction:"decrement"];
}
- (BOOL)isAccessibilitySelectorAllowed:(SEL)selector {
    if (selector == @selector(accessibilityPerformPress))
        return entry.enabled && entry.press;
    if (selector == @selector(accessibilityPerformIncrement) || selector == @selector
                                                                    (accessibilityPerformDecrement))
        return entry.enabled && entry.adjustable;
    if (selector == @selector(setAccessibilityFocused:))
        return entry.enabled && entry.focusable;
    if (selector == @selector(setAccessibilitySelectedTextRange:))
        return entry.enabled && entry.focusable && bool(entry.ranges);
    if (selector == @selector(setAccessibilityValue:))
        return entry.numeric() && entry.enabled && entry.focusable && entry.adjustable;
    return [super isAccessibilitySelectorAllowed:selector];
}
@end

@implementation HapantaSurface
- (BOOL)isAccessibilityElement {
    return NO;
}
- (NSArray*)accessibilityChildren {
    return elements;
}
- (void)updateAccessibility {
    NSMutableArray<HapantaElement*>* next = [NSMutableArray array];
    NSMutableDictionary<NSString*, HapantaElement*>* remaining = [NSMutableDictionary dictionary];
    for (HapantaElement* item in elements)
        remaining[stringOf(item->entry.key)] = item;
    HapantaElement* focus = nil;
    bool changed = false;
    bool layout = NO;
    for (auto& description : device->elements) {
        auto key = stringOf(description.key);
        HapantaElement* item = remaining[key];
        if (!item || item->entry.kind != description.kind) {
            item = [[HapantaElement alloc] init];
            item->host = self;
            layout = YES;
        } else
            [remaining removeObjectForKey:key];
        if (description.focused) {
            focus = item;
            changed = !item->entry.focused;
        }
        bool announce = item->entry.value != description.value ||
                        item->entry.checked != description.checked ||
                        item->entry.position != description.position;
        bool selected = description.ranges &&
                        (item->entry.caret != description.caret || item->entry.anchor != description.anchor);
        item->entry = description;
        [next addObject:item];
        if (announce && description.focused && !changed)
            NSAccessibilityPostNotification(item, NSAccessibilityValueChangedNotification);
        if (selected && description.focused && !changed)
            NSAccessibilityPostNotification(item, NSAccessibilitySelectedTextChangedNotification);
    }
    for (HapantaElement* retired in remaining.allValues)
        retired->host = nil;
    elements = next;
    auto input = focusedEditor(device);
    if (!input || input->key != editor || input->locked) {
        if (marked.length) {
            [self.inputContext discardMarkedText];
            [self unmarkText];
        }
        editor = input ? input->key : std::string{};
    }
    if (layout || remaining.count)
        NSAccessibilityPostNotification(self, NSAccessibilityLayoutChangedNotification);
    if (focus && changed)
        NSAccessibilityPostNotification(focus, NSAccessibilityFocusedUIElementChangedNotification);
}
- (BOOL)isFlipped {
    return YES;
}
- (BOOL)acceptsFirstResponder {
    return YES;
}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    return YES;
}
- (void)enqueue:(hd::Input)input {
    if (inbox) {
        input.window = owner;
        inbox->push_back(std::move(input));
    }
}
- (BOOL)windowShouldClose:(NSWindow*)sender {
    hd::Input input;
    input.type = hd::Input::close;
    [self enqueue:input];
    return NO;
}
- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    if (device && size.width >= 1 && size.height >= 1) {
        device->width = int(size.width);
        device->height = int(size.height);
        hd::Input input;
        input.type = hd::Input::resize;
        [self enqueue:input];
    }
}
- (void)pointer:(NSEvent*)event type:(hd::Input::Type)type {
    NSPoint pt = [self convertPoint:event.locationInWindow fromView:nil];
    hd::Input input;
    input.type = type;
    if (type == hd::Input::down)
        input.clicks = int(event.clickCount);
    input.x = int(pt.x);
    input.y = int(pt.y);
    input.shift = (event.modifierFlags & NSEventModifierFlagShift) != 0;
    if (type == hd::Input::wheel) {
        auto dx = event.scrollingDeltaX, dy = event.scrollingDeltaY;
        bool horizontal = std::abs(dx) > std::abs(dy);
        auto amount = -(horizontal ? dx : dy);
        input.shift = input.shift || horizontal;
        if (event.hasPreciseScrollingDeltas) {
            wheelRemainder += amount / 36.;
            input.delta = int(wheelRemainder);
            wheelRemainder -= input.delta;
            if (!input.delta)
                return;
        } else
            input.delta = amount < 0 ? -1 : 1;
    }
    [self enqueue:input];
}
- (void)mouseDown:(NSEvent*)event {
    [self.window makeFirstResponder:self];
    [self pointer:event type:hd::Input::down];
}
- (void)mouseUp:(NSEvent*)event {
    [self pointer:event type:hd::Input::up];
}
- (void)mouseDragged:(NSEvent*)event {
    [self pointer:event type:hd::Input::drag];
}
- (void)mouseMoved:(NSEvent*)event {
    [self pointer:event type:hd::Input::move];
}
- (void)scrollWheel:(NSEvent*)event {
    [self pointer:event type:hd::Input::wheel];
}
- (void)editingKey:(const char*)key shift:(BOOL)shift {
    hd::Input event;
    event.type = hd::Input::key;
    event.control = true;
    event.shift = shift;
    event.name = key;
    [self enqueue:event];
}
- (BOOL)validateMenuItem:(NSMenuItem*)item {
    auto input = focusedEditor(device);
    SEL action = item.action;
    if (action == @selector(undo:))
        return input && input->undo;
    if (action == @selector(redo:))
        return input && input->redo;
    if (action == @selector(cut:) || action == @selector(copy:))
        return input && !input->masked && input->anchor != input->caret &&
               (action == @selector(copy:) || !input->locked);
    if (action == @selector(paste:))
        return input && !input->locked;
    if (action == @selector(selectAll:))
        return input != nullptr;
    return YES;
}
- (void)undo:(id)sender {
    [self editingKey:"Z" shift:NO];
}
- (void)redo:(id)sender {
    [self editingKey:"Z" shift:YES];
}
- (void)copy:(id)sender {
    [self editingKey:"C" shift:NO];
}
- (void)cut:(id)sender {
    [self editingKey:"X" shift:NO];
}
- (void)paste:(id)sender {
    [self editingKey:"V" shift:NO];
}
- (void)selectAll:(id)sender {
    [self editingKey:"A" shift:NO];
}
- (void)keyDown:(NSEvent*)event {
    hd::Input input;
    input.type = hd::Input::key;
    input.name = keyName(event);
    input.shift = (event.modifierFlags & NSEventModifierFlagShift) != 0;
    input.control = (event.modifierFlags & (NSEventModifierFlagControl | NSEventModifierFlagCommand)) != 0;
    input.alt = (event.modifierFlags & NSEventModifierFlagOption) != 0;
    if (input.control && input.name == "W") {
        [self.window performClose:nil];
        return;
    }
    if (input.control && input.name == "Q") {
        input.type = hd::Input::quit;
        [self enqueue:input];
        return;
    }
    if (auto* field = focusedEditor(device)) {
        // Option enters accents and international characters unless this
        // window explicitly binds the corresponding key as a shortcut.
        bool shortcut = false;
        if (input.alt && !input.control) {
            auto chord = std::string(input.shift ? "Alt+Shift+" : "Alt+") + input.name;
            for (auto& item : device->elements)
                if (item.enabled && item.shortcut == chord)
                    shortcut = true;
        }
        bool arrow = input.name == "Left" || input.name == "Right";
        if (!shortcut && input.alt && !input.control &&
            (arrow || input.name == "Backspace" || input.name == "Delete")) {
            input.alt = false;
            input.control = true;
        } else if (arrow && (event.modifierFlags & NSEventModifierFlagCommand)) {
            input.name = input.name == "Left" ? "Home" : "End";
            input.control = false;
        } else if (!input.control && !shortcut && !field->locked &&
                   (marked.length || input.name.size() <= 1 || input.name == "Space")) {
            [self interpretKeyEvents:@[ event ]];
            return;
        }
    }
    [self enqueue:input];
}
- (void)insertText:(id)value replacementRange:(NSRange)range {
    NSString* s = [value isKindOfClass:[NSAttributedString class]] ? [value string] : value;
    if (marked.length)
        range = replacement;
    [self unmarkText];
    auto field = focusedEditor(device);
    if (!field || field->locked || !s.length)
        return;
    hd::Input input;
    input.type = hd::Input::key;
    if (!field->masked && range.location != NSNotFound && !byteRange(*field, range, input))
        return;
    auto size = [s lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
    if (size > 65536 || !s.UTF8String)
        return;
    input.typed.assign(s.UTF8String, size);
    if (input.typed == " ")
        input.name = "Space";
    [self enqueue:input];
}
- (void)setMarkedText:(id)value selectedRange:(NSRange)selected replacementRange:(NSRange)range {
    auto field = focusedEditor(device);
    if (!field || field->locked)
        return;
    NSString* next = [value isKindOfClass:[NSAttributedString class]] ? [value string] : value;
    if (!marked.length) {
        replacement = range.location == NSNotFound ? selectedRangeOf(field) : range;
        if (field->masked)
            replacement = NSMakeRange(0, 0);
        else if (!validRange(replacement, stringOf(field->value).length))
            return;
    }
    marked = [next copy];
    selection = validRange(selected, marked.length) ? selected : NSMakeRange(marked.length, 0);
    [self setNeedsDisplay:YES];
}
- (void)unmarkText {
    marked = nil;
    [self setNeedsDisplay:YES];
}
- (BOOL)hasMarkedText {
    return marked.length > 0;
}
- (NSRange)selectedRange {
    if (marked.length)
        return NSMakeRange(replacement.location + selection.location, selection.length);
    auto field = focusedEditor(device);
    return field && field->masked ? NSMakeRange(0, 0) : selectedRangeOf(field);
}
- (NSRange)markedRange {
    return marked.length ? NSMakeRange(replacement.location, marked.length) : NSMakeRange(NSNotFound, 0);
}
- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText {
    return @[];
}
- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual {
    auto field = focusedEditor(device);
    if (!field || field->masked)
        return nil;
    auto current = stringOf(field->value);
    if (marked.length && validRange(replacement, current.length))
        current = [current stringByReplacingCharactersInRange:replacement withString:marked];
    if (!validRange(range, current.length))
        return nil;
    if (actual)
        *actual = range;
    return [[NSAttributedString alloc] initWithString:[current substringWithRange:range]];
}
- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    auto field = focusedEditor(device);
    auto glyph = field ? glyphAtPoint(self, *field, point) : nullptr;
    if (!glyph)
        return NSNotFound;
    auto index = textRange(*field, glyph->begin, glyph->end).location;
    if (marked.length && index >= replacement.location) {
        if (index < NSMaxRange(replacement))
            return replacement.location;
        index = index - replacement.length + marked.length;
    }
    return index;
}
- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual {
    auto field = focusedEditor(device);
    auto selected = [self selectedRange];
    if (field && field->ranges && !marked.length && (range.length || range.location != selected.location)) {
        auto content = stringOf(field->value);
        if (range.location < content.length) {
            auto cluster = [content rangeOfComposedCharacterSequenceAtIndex:range.location];
            auto offset =
                [[content substringToIndex:cluster.location] lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
            if (auto glyph = field->at(offset)) {
                if (actual)
                    *actual = textRange(*field, glyph->begin, glyph->end);
                return onScreen(self, glyph->rect);
            }
        }
    }
    if (actual)
        *actual = selected;
    return field ? onScreen(self, device->insertion) : NSZeroRect;
}
- (void)doCommandBySelector:(SEL)selector {
    if (selector == @selector(cancelOperation:))
        [self unmarkText];
}
- (void)drawRect:(NSRect)invalid {
    for (size_t i = 0; i < drawing.size(); ++i) {
        auto& op = drawing[i];
        if (!NSIntersectsRect(rectOf(op.clip), invalid))
            continue;
        [NSGraphicsContext saveGraphicsState];
        NSRectClip(rectOf(op.clip));
        NSColor* color = colorOf(op.ink);
        [color set];
        NSRect r = rectOf(op.rect);
        if (op.type == hd::Draw::box) {
            if (op.weight)
                [[NSBezierPath bezierPathWithRoundedRect:r xRadius:op.weight yRadius:op.weight] fill];
            else
                NSRectFill(r);
        } else if (op.type == hd::Draw::line) {
            NSBezierPath* path = [NSBezierPath bezierPath];
            path.lineWidth = op.weight;
            path.lineCapStyle = NSLineCapStyleRound;
            [path moveToPoint:r.origin];
            [path lineToPoint:NSMakePoint(op.rect.right(), op.rect.bottom())];
            [path stroke];
        } else if (op.type == hd::Draw::label) {
            NSDictionary* attributes =
                @{NSFontAttributeName : faceOf(op.face), NSForegroundColorAttributeName : color};
            if (op.rtl) {
                auto style = [NSMutableParagraphStyle new];
                style.baseWritingDirection = NSWritingDirectionRightToLeft;
                style.alignment = NSTextAlignmentLeft;
                auto adjusted = [attributes mutableCopy];
                adjusted[NSParagraphStyleAttributeName] = style;
                attributes = adjusted;
            }
            NSString* caption = stringOf(op.word);
            NSSize size = [caption sizeWithAttributes:attributes];
            auto point = NSMakePoint(r.origin.x, NSMidY(r) - size.height / 2);
            [caption drawAtPoint:point withAttributes:attributes];
        } else {
            NSBitmapImageRep* bitmap = images[@(i)];
            [bitmap drawInRect:r
                      fromRect:NSZeroRect
                     operation:NSCompositingOperationSourceOver
                      fraction:1
                respectFlipped:YES
                         hints:nil];
        }
        [NSGraphicsContext restoreGraphicsState];
    }
    auto input = focusedEditor(device);
    if (marked.length && input && device->insertion.h > 0) {
        NSString* preview = input->masked ? @"•••" : marked;
        [preview drawAtPoint:rectOf(device->insertion).origin
              withAttributes:@{
                  NSFontAttributeName : [NSFont systemFontOfSize:16],
                  NSForegroundColorAttributeName : NSColor.textColor,
                  NSBackgroundColorAttributeName : NSColor.textBackgroundColor,
                  NSUnderlineStyleAttributeName : @(NSUnderlineStyleSingle)
              }];
    }
}
@end

// Quit from the Dock or the menu follows the same close and veto path as
// the keyboard. AppKit must not exit while a desktop job still owns work.
@interface HapantaApplication : NSObject <NSApplicationDelegate>
@end
@implementation HapantaApplication
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)sender {
    for (NSWindow* window in sender.windows) {
        if ([window.contentView isKindOfClass:[HapantaSurface class]]) {
            hd::Input event;
            event.type = hd::Input::quit;
            [(HapantaSurface*)window.contentView enqueue:event];
            break;
        }
    }
    return NSTerminateCancel;
}
@end

namespace {
void applicationMenu() {
    if (NSApp.mainMenu)
        return;
    auto bar = [[NSMenu alloc] initWithTitle:@""];
    auto section = [&](NSString* title) {
        auto parent = [bar addItemWithTitle:title action:nullptr keyEquivalent:@""];
        auto menu = [[NSMenu alloc] initWithTitle:title];
        parent.submenu = menu;
        return menu;
    };
    NSString* name = NSProcessInfo.processInfo.processName;
    auto app = section(name);
    [app addItemWithTitle:[@"Hide " stringByAppendingString:name] action:@selector(hide:) keyEquivalent:@"h"];
    [app addItem:[NSMenuItem separatorItem]];
    [app addItemWithTitle:[@"Quit " stringByAppendingString:name]
                   action:@selector(terminate:)
            keyEquivalent:@"q"];
    auto edit = section(@"Edit");
    [edit addItemWithTitle:@"Undo" action:@selector(undo:) keyEquivalent:@"z"];
    [edit addItemWithTitle:@"Redo" action:@selector(redo:) keyEquivalent:@"Z"];
    [edit addItem:[NSMenuItem separatorItem]];
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    auto windows = section(@"Window");
    [windows addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    [windows addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [windows addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];
    NSApp.mainMenu = bar;
    NSApp.windowsMenu = windows;
}
} // namespace

namespace hap::rt::lib::ui::display {
namespace {
NSBitmapImageRep* bitmapOf(V pixels) {
    auto w = pixels.shape[1].length, h = pixels.shape[0].length;
    pixels.shape = vector_shape(pixels.size());
    auto source = octet_view(pixels);
    NSBitmapImageRep* bitmap =
        [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                pixelsWide:w
                                                pixelsHigh:h
                                             bitsPerSample:8
                                           samplesPerPixel:4
                                                  hasAlpha:YES
                                                  isPlanar:NO
                                            colorSpaceName:NSDeviceRGBColorSpace
                                              bitmapFormat:NSBitmapFormatAlphaNonpremultiplied
                                               bytesPerRow:w * 4
                                              bitsPerPixel:32];
    require(bitmap != nil, "image allocation failed");
    std::memcpy(bitmap.bitmapData, source.data(), source.size());
    return bitmap;
}
struct AppleWindow final : Device {
    NSWindow* __strong handle;
    HapantaSurface* __strong view;
    AppleWindow(std::deque<Input>& inbox, const Window& w, bool hidden) {
        listening = true;
        width = int(count(cell(w.size, 0)));
        height = int(count(cell(w.size, 1)));
        auto bounds = NSMakeRect(0, 0, width, height);
        NSWindowStyleMask flags = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                  NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
        handle = [[NSWindow alloc] initWithContentRect:bounds
                                             styleMask:flags
                                               backing:NSBackingStoreBuffered
                                                 defer:NO];
        handle.releasedWhenClosed = NO;
        handle.contentMinSize = NSMakeSize(count(cell(w.minimum, 0)), count(cell(w.minimum, 1)));
        handle.title = stringOf(w.title);
        handle.acceptsMouseMovedEvents = YES;
        view = [[HapantaSurface alloc] initWithFrame:bounds];
        view->owner = w.key;
        view->inbox = &inbox;
        view->device = this;
        view->images = [NSMutableDictionary dictionary];
        handle.contentView = view;
        handle.delegate = view;
        [handle makeFirstResponder:view];
        if (w.centered)
            [handle center];
        else
            [handle cascadeTopLeftFromPoint:NSZeroPoint];
        if (!hidden)
            [handle makeKeyAndOrderFront:nil];
    }
    ~AppleWindow() override {
        @autoreleasepool {
            view->inbox = nullptr;
            view->device = nullptr;
            handle.delegate = nil;
            [handle orderOut:nil];
            [handle close];
        }
    }
    Answer perform(const Request& request) override {
        @autoreleasepool {
            if (request.type == Request::read) {
                NSString* value = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
                if (!value)
                    return {"empty", {}};
                auto length = [value lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
                if (length > request.limit)
                    return {"limit", {}};
                return {"read", std::string(value.UTF8String, length)};
            }
            if (request.type == Request::write) {
                auto board = NSPasteboard.generalPasteboard;
                [board clearContents];
                if ([board setString:stringOf(request.value) forType:NSPasteboardTypeString])
                    return {"written", {}};
                return {};
            }
            NSSavePanel* panel;
            if (request.type == Request::save) {
                panel = [NSSavePanel savePanel];
                if (!request.value.empty())
                    panel.nameFieldStringValue = stringOf(request.value);
            } else {
                auto files = [NSOpenPanel openPanel];
                files.canChooseFiles = YES;
                files.canChooseDirectories = NO;
                files.allowsMultipleSelection = NO;
                files.resolvesAliases = NO;
                panel = files;
            }
            if (!request.title.empty())
                panel.title = stringOf(request.title);
            if ([panel runModal] != NSModalResponseOK)
                return {"cancelled", {}};
            if (!panel.URL.isFileURL || !panel.URL.fileSystemRepresentation)
                return {};
            return {"path", panel.URL.fileSystemRepresentation};
        }
    }
    void cursor(Cursor shape) override {
        @autoreleasepool {
            NSCursor* pointer = shape == Cursor::hand      ? NSCursor.pointingHandCursor
                                : shape == Cursor::caret   ? NSCursor.IBeamCursor
                                : shape == Cursor::divider ? NSCursor.resizeLeftRightCursor
                                                           : NSCursor.arrowCursor;
            [pointer set];
        }
    }
    int measure(const Face& face, const std::string& value) override {
        @autoreleasepool {
            NSSize size = [stringOf(value) sizeWithAttributes:@{NSFontAttributeName : faceOf(face)}];
            return static_cast<int>(std::ceil(size.width));
        }
    }
    void present(const std::string& title, const std::vector<Draw>& paint) override {
        @autoreleasepool {
            handle.title = stringOf(title);
            view->drawing = paint;
            [view->images removeAllObjects];
            for (size_t i = 0; i < paint.size(); ++i) {
                auto& op = paint[i];
                if (op.type != Draw::image)
                    continue;
                view->images[@(i)] = bitmapOf(field(op.source->properties, "pixels"));
                view->drawing[i].source = nullptr;
            }
            [view updateAccessibility];
            [view setNeedsDisplay:YES];
            [handle displayIfNeeded];
        }
    }
};
struct AppleDesktop final : Host {
    std::deque<Input> events;
    bool active = false;
    HapantaApplication* __strong delegate;
    NSImage* __strong previousIcon;
    NSImage* __strong icon;
    ~AppleDesktop() override {
        @autoreleasepool {
            if (icon && active)
                NSApp.applicationIconImage = previousIcon;
            if (delegate && NSApp.delegate == delegate)
                NSApp.delegate = nil;
        }
    }
    std::unique_ptr<Device> open(const Window& window, bool hidden, const V& pixels) override {
        @autoreleasepool {
            if (!icon && pixels.shape.size() == 3) {
                auto rep = bitmapOf(pixels);
                icon = [[NSImage alloc] initWithSize:rep.size];
                [icon addRepresentation:rep];
            }
            if (!active && !hidden) {
                [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
                if (icon) {
                    previousIcon = NSApp.applicationIconImage;
                    NSApp.applicationIconImage = icon;
                }
                if (!NSApp.delegate) {
                    delegate = [HapantaApplication new];
                    NSApp.delegate = delegate;
                }
                applicationMenu();
                if (@available(macOS 14.0, *))
                    [NSApp activate];
                else
                    [NSApp activateIgnoringOtherApps:YES];
                active = true;
            }
            auto result = std::make_unique<AppleWindow>(events, window, hidden);
            if (icon)
                result->handle.miniwindowImage = icon;
            return result;
        }
    }
    Input wait(int timeout) override {
        @autoreleasepool {
            if (events.empty()) {
                auto deadline = [NSDate dateWithTimeIntervalSinceNow:timeout / 1000.];
                NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                    untilDate:deadline
                                                       inMode:NSDefaultRunLoopMode
                                                      dequeue:YES];
                if (event)
                    [NSApp sendEvent:event];
                [NSApp updateWindows];
            }
            if (!events.empty()) {
                auto input = std::move(events.front());
                events.pop_front();
                return input;
            }
        }
        return {};
    }
};
} // namespace
std::unique_ptr<Host> connect() {
    if (!pthread_main_np())
        return {};
    @autoreleasepool {
        if (![NSApplication sharedApplication] || !NSScreen.screens.count)
            return {};
        static bool started = false;
        if (!started) {
            [NSApp finishLaunching];
            started = true;
        }
        return std::make_unique<AppleDesktop>();
    }
}
} // namespace hap::rt::lib::ui::display
