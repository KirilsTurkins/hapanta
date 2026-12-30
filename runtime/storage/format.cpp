#include "storage/format.hpp"
#include <cmath>

namespace hap::rt::lib::db::local {
void Output::key(const Key& spec) {
    text(spec.name);
    names(spec.names);
    byte(spec.unique);
    byte(spec.primary);
}
void Output::schema(const Layout& layout) {
    u32(layout.columns.size());
    for (auto& field : layout.columns) {
        text(field.name);
        byte(static_cast<uint8_t>(field.type));
        byte(field.required);
    }
    u32(layout.keys.size());
    for (auto& index : layout.keys)
        key(index);
    u32(layout.relations.size());
    for (auto& rel : layout.relations) {
        names(rel.fields);
        text(rel.parent);
        names(rel.target);
        byte(rel.cascade);
    }
}
void Output::row(const Row& values) {
    u32(values.size());
    for (auto& v : values) {
        byte(static_cast<uint8_t>(v.index()));
        switch (v.index()) {
        case 0:
            break;
        case 1:
            u64(std::bit_cast<uint64_t>(number(v)));
            break;
        case 2:
            u64(std::bit_cast<uint64_t>(std::get<double>(v)));
            break;
        case 3:
            text(std::get<std::string>(v));
            break;
        case 4: {
            auto& blob = std::get<Blob>(v);
            text({reinterpret_cast<const char*>(blob.data()), blob.size()});
            break;
        }
        default:
            throw Error("bindingFailed");
        }
    }
}
void Output::edit(const Change& op, uint64_t origin) {
    byte(static_cast<uint8_t>(op.edit));
    text(op.name);
    switch (op.edit) {
    case Edit::create:
        schema(*op.layout);
        break;
    case Edit::drop:
        break;
    case Edit::add_index:
        key(op.index);
        break;
    case Edit::drop_index:
        text(op.index.name);
        break;
    case Edit::erase:
        u64(op.id);
        break;
    case Edit::store: {
        u64(op.id);
        auto start = data.size();
        row(*op.entry->data);
        auto size = data.size() - start;
        check(size <= max_row, "limit");
        op.entry->address = origin + start;
        op.entry->length = static_cast<uint32_t>(size);
        break;
    }
    }
}
Strings Input::names() {
    Strings result(count());
    for (auto& field : result)
        field = text();
    return result;
}
Key Input::key() {
    return {text(), names(), bit(), bit()};
}
Layout Input::schema(const std::string& table) {
    Layout layout;
    layout.name = table;
    layout.columns.resize(count());
    for (auto& field : layout.columns) {
        field.name = text();
        field.type = static_cast<Type>(byte());
        check(field.type >= Type::integer && field.type <= Type::bytes, "integrityFailed");
        field.required = bit();
    }
    layout.keys.resize(count());
    for (auto& spec : layout.keys)
        spec = key();
    layout.relations.resize(count());
    for (auto& ref : layout.relations) {
        ref.fields = names();
        ref.parent = text();
        ref.target = names();
        ref.cascade = bit();
    }
    return layout;
}
Row Input::row() {
    Row result(count());
    for (auto& v : result) {
        switch (byte()) {
        case 0:
            break;
        case 1:
            v = std::bit_cast<int64_t>(u64());
            break;
        case 2:
            v = std::bit_cast<double>(u64());
            check(std::isfinite(std::get<double>(v)), "integrityFailed");
            break;
        case 3:
            v = text();
            break;
        case 4: {
            auto binary = take(u32());
            v = Blob(binary.begin(), binary.end());
            break;
        }
        default:
            throw Error("integrityFailed");
        }
    }
    return result;
}
Change Input::edit(uint64_t origin) {
    auto kind = static_cast<Edit>(byte());
    Change op(kind, text());
    switch (kind) {
    case Edit::create:
        op.layout = std::make_shared<Layout>(schema(op.name));
        break;
    case Edit::drop:
        break;
    case Edit::add_index:
        op.index = key();
        break;
    case Edit::drop_index:
        op.index.name = text();
        break;
    case Edit::erase:
        op.id = u64();
        break;
    case Edit::store: {
        op.id = u64();
        auto start = pos;
        op.entry = std::make_shared<Entry>();
        op.entry->data = std::make_shared<Row>(row());
        auto size = pos - start;
        check(size <= max_row, "integrityFailed");
        op.entry->address = origin + start;
        op.entry->length = static_cast<uint32_t>(size);
        break;
    }
    default:
        throw Error("integrityFailed");
    }
    return op;
}
} // namespace hap::rt::lib::db::local
