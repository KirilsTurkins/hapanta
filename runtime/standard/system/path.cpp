#include "standard/data/library.hpp"
#include "standard/system/path.hpp"

namespace hap::rt::lib {
// The host accepts only individual components, including those supplied
// as records. Parsing paths and reporting scalar offsets belong to std.io.path.
bool valid_segment(std::string_view name) {
    return !name.empty() && name != "." && name != ".." && name.find_first_of("/\\:\0", 0, 4) == name.npos;
}
V directory_entries(Strings names, Bytes types) {
    auto shape = vector_shape(types.size());
    return tag("entries", record({{"names", texts(std::move(names))},
                                  {"types", stored(Kind::u8, std::move(types), std::move(shape))}}));
}
Strings path_parts(const V& x) {
    auto segments = field(x, "segments");
    positional(segments);
    require(segments.kind == Kind::text && segments.size(), "invalid relative path");
    const auto& parts = segments.get<Strings>();
    for (auto& s : parts)
        require(valid_segment(s), "invalid path segment");
    return parts;
}

} // namespace hap::rt::lib
