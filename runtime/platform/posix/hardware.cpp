#include "standard/data/providers.hpp"
#include "standard/system/machine.hpp"
#include <cstdio>
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#else
#include <bit>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <linux/input-event-codes.h>
#endif

namespace hap::rt::lib {
namespace {
constexpr size_t device_limit = 4096;
V capabilities(uint32_t type, V data) {
    return record({{"type", natural(type)}, {"capabilities", std::move(data)}});
}
V hid(unsigned vendor, unsigned product, unsigned page, unsigned usage) {
    return capabilities(2, record({{"vendor", natural(vendor)},
                                   {"product", natural(product)},
                                   {"page", natural(page)},
                                   {"usage", natural(usage)}}));
}
V usb(unsigned vendor, unsigned product, const std::string& location) {
    char label[32]{};
    std::snprintf(label, sizeof(label), "usb:%04x:%04x:", vendor, product);
    return text(label + location);
}
#ifdef __APPLE__
// Only inspect registry properties. No IOHID client, input monitoring or
// permission prompt is needed to list the visible devices.
struct Entry {
    io_object_t value = IO_OBJECT_NULL;
    ~Entry() {
        if (value)
            IOObjectRelease(value);
    }
    unsigned number(CFStringRef key) const {
        auto valueRef = IORegistryEntryCreateCFProperty(value, key, kCFAllocatorDefault, 0);
        if (!valueRef)
            return 0;
        int n = 0;
        if (CFGetTypeID(valueRef) == CFNumberGetTypeID())
            CFNumberGetValue(static_cast<CFNumberRef>(valueRef), kCFNumberIntType, &n);
        CFRelease(valueRef);
        return static_cast<unsigned>(n);
    }
};
bool devices(Cells& rows, bool bus) {
    Entry iter;
    auto match = IOServiceMatching(bus ? "IOUSBHostDevice" : "IOHIDDevice");
    if (!match || IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter.value) != KERN_SUCCESS)
        return false;
    for (;;) {
        Entry item{IOIteratorNext(iter.value)};
        if (!item.value)
            break;
        if (rows.size() == device_limit)
            return false;
        if (bus) {
            uint64_t id;
            if (IORegistryEntryGetRegistryEntryID(item.value, &id) == KERN_SUCCESS)
                rows.push_back(
                    usb(item.number(CFSTR("idVendor")), item.number(CFSTR("idProduct")), std::to_string(id)));
        } else {
            rows.push_back(hid(item.number(CFSTR("VendorID")), item.number(CFSTR("ProductID")),
                               item.number(CFSTR("PrimaryUsagePage")), item.number(CFSTR("PrimaryUsage"))));
        }
    }
    return IOIteratorIsValid(iter.value);
}
#else
namespace fs = std::filesystem;
bool hex(const fs::path& path, unsigned& value) {
    std::ifstream input(path);
    return bool(input >> std::hex >> value);
}
V input(const fs::path& path) {
    std::ifstream keys(path / "capabilities/key");
    // sysfs lists the most significant machine word first.
    std::vector<unsigned long> words;
    unsigned long word;
    while (keys >> std::hex >> word)
        words.push_back(word);
    auto key = [&](unsigned code) {
        constexpr unsigned width = sizeof(word) * 8;
        auto slot = code / width;
        return slot < words.size() && (words[words.size() - 1 - slot] & (1ul << (code % width)));
    };
    if (key(KEY_A) && key(KEY_ENTER)) {
        unsigned total = 0;
        for (unsigned i = 1; i < BTN_MISC; ++i)
            total += key(i);
        return capabilities(1, record({{"keys", natural(total)}}));
    }
    if (key(BTN_LEFT)) {
        unsigned total = 0;
        for (unsigned i = BTN_MOUSE; i < BTN_JOYSTICK; ++i)
            total += key(i);
        return capabilities(0, record({{"buttons", natural(total)}}));
    }
    unsigned vendor = 0, product = 0;
    hex(path / "id/vendor", vendor);
    hex(path / "id/product", product);
    return hid(vendor, product, 0, 0);
}
bool devices(Cells& rows, bool bus) {
    std::error_code ec;
    fs::directory_iterator item(bus ? "/sys/bus/usb/devices" : "/sys/class/input", ec), end;
    if (ec == std::errc::no_such_file_or_directory)
        return true;
    for (; !ec && item != end; item.increment(ec)) {
        const auto& base = item->path();
        auto name = base.filename().string();
        if (bus) {
            unsigned vendor, product;
            if (!hex(base / "idVendor", vendor) || !hex(base / "idProduct", product))
                continue;
            if (rows.size() == device_limit)
                return false;
            rows.push_back(usb(vendor, product, name));
        } else if (name.starts_with("input")) {
            if (rows.size() == device_limit)
                return false;
            rows.push_back(input(base));
        }
    }
    return !ec;
}
#endif
} // namespace
HAP_STD(machine,Usb){
    handle<Machine>(a);
    Cells rows;
    if (!devices(rows, true))
        return outcome(rows.size() == device_limit ? "limit" : "unavailable");
    return tag("devices", list(rows));
}
HAP_STD(machine,Devices){
    handle<Machine>(a);
    Cells rows;
    if (!devices(rows, false))
        return outcome("unavailable");
    return tag("devices", boxed(rows));
}
} // namespace hap::rt::lib
