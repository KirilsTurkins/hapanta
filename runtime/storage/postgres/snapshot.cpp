#include "storage/postgres/wire.hpp"
#include "storage/format.hpp"
#include "standard/storage/schema.hpp"
#include "storage/file.hpp"
namespace hap::rt::lib::db::pg {
namespace {
constexpr View magic = "Hapanta PG 1\r\n";
const Strings system_tables{"hap_history", "hap_tables",   "hap_indexes", "hap_versions",
                            "hap_meta",    "hap_receipts", "hap_streams", "hap_batches",
                            "hap_jobs",    "hap_schedule", "hap_replays"};
struct Snapshot {
    local::io::Snapshot file;
    uint64_t at = 0;
    explicit Snapshot(const std::string& path) : file(path) {}
    void put(View value) {
        expect(value.size() <= local::max_row, "limit");
        auto size = static_cast<uint32_t>(value.size());
        local::io::write(file.value, at, {reinterpret_cast<const char*>(&size), sizeof(size)});
        at += sizeof(size);
        if (size)
            local::io::write(file.value, at, value);
        at += size;
    }
    void close() {
        file.publish();
    }
};
struct Archive {
    SnapshotSource& input;
    uint64_t at = 0;
    std::map<std::string, uint64_t> sections;
    std::string get() {
        auto prefix = input.read(at, 4);
        at += 4;
        auto size = local::Input{prefix}.u32();
        expect(size <= local::max_row, "integrityFailed");
        auto data = input.read(at, size);
        at += size;
        return data;
    }
    explicit Archive(SnapshotSource& source) : input(source) {
        expect(get() == magic, "integrityFailed");
        for (;;) {
            auto name = get();
            if (name.empty())
                break;
            expect(name.size() <= 63 && sections.size() < 4096 && sections.emplace(name, at).second,
                   "integrityFailed");
            while (!get().empty())
                context.poll();
        }
        expect(at == uint64_t(input.length), "integrityFailed");
    }
    void load(Engine& target, const std::string& name) {
        auto section = sections.find(name);
        expect(section != sections.end(), "integrityFailed");
        at = section->second;
        sections.erase(section);
        std::string statement;
        size_t width = 0;
        for (;;) {
            context.poll();
            auto body = get();
            if (body.empty())
                break;
            local::Input data{body};
            auto values = data.row();
            expect(data.done() && !values.empty(), "integrityFailed");
            if (statement.empty()) {
                // Both the table name and the column order originate in
                // the installed schema. The archive contains no SQL.
                statement = "INSERT INTO " + name + " VALUES(";
                width = values.size();
                for (size_t i = 0; i < width; ++i)
                    statement += i ? ",?" : "?";
                statement += ")";
            }
            expect(values.size() == width, "integrityFailed");
            Cells args;
            for (auto& item : values)
                args.push_back(local::hapanta(item));
            expect(target.execute(statement, args) == 1, "restoreFailed");
        }
    }
};
} // namespace
void backup(Engine& source, const std::string& path) {
    Transaction tx(source, "repeatableRead");
    Strings tables = system_tables;
    for (auto& item : source.query("SELECT name FROM hap_tables ORDER BY name"))
        tables.push_back("hap_row_" + digest(string(item.front())).substr(0, 32));
    expect(tables.size() < 4096, "limit");
    Snapshot out(path);
    out.put(magic);
    for (auto& name : tables) {
        out.put(name);
        auto rows = source.statement("SELECT * FROM " + name, {});
        Cells row;
        while (rows->fetch(row)) {
            context.poll();
            local::Row values;
            for (auto& cell : row)
                values.push_back(local::parameter(cell));
            local::Output encoded;
            encoded.row(values);
            out.put(encoded.data);
        }
        out.put({});
    }
    out.put({});
    out.close();
    tx.commit();
}
void restore(Engine& target, SnapshotSource& source, const Schema& schema) {
    Archive archive(source);
    Transaction tx(target, "serializable", true);
    expect(target.query("SELECT 1 FROM information_schema.tables WHERE table_schema=current_schema() LIMIT 1")
               .empty(),
           "destinationNotEmpty");
    auto order = rebuild(target, schema);
    for (auto& table : system_tables)
        archive.load(target, table);
    for (auto& table : order)
        archive.load(target, table);
    expect(archive.sections.empty() && current(target).identity == schema.identity, "incompatibleSchema");
    for (auto& pair : schema.tables)
        checked(target, pair.second);
    tx.commit();
}
} // namespace hap::rt::lib::db::pg
