// MachineInterface_SchemaMutation (spec 067, T140; FR-025, SC-008): a renamed field fails the schema.
//
// For every kind of event, for each of the two reports (`capabilities` and `shader`), a valid instance (schema_instances/, one JSON value
// each) is read, and for each field that the schema REQUIRES of that instance, in the object itself and in every object and array item below it,
// a copy of the instance with that one field renamed is written and given to the schema checker (mi_schema), which must refuse it
// (status 1: the checker decided, and the copy is invalid). For `stats` that includes every one of the 64 names of `values.required`.
//
// What the checks rest on:
//   - the unchanged instance is valid first (status 0), so a refusal is the rename's;
//   - the fields come from the schema file, not from a list of the test: a required field that the schema gains is mutated at once, and an
//     instance that lacks one is reported, so the instance files cannot fall behind the schema;
//   - which required lists apply to an instance is decided like the schema's `oneOf` does: a branch applies when every `const` and `enum` it
//     states about a property holds for the instance (the `type` of an event, the `status` and `format` of a shader);
//   - every kind of event the schema lists has an instance, and every instance file is read by one case (a check that reads nothing fails).
// Optional fields are not mutated: a renamed optional field is a new unknown field, which a consumer ignores.
//
//   test_schema_mutation <mi_schema> <work dir> <instances dir> <events.schema.json> <capabilities.schema.json> <sloinfo.schema.json>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "mi_driver.h"
#include "mi_json.h"
#include "mi_stream_util.h"

using namespace miu;
using mi::SJson;

namespace {

    std::string g_checker;
    fs::path g_work;

    // The status of mi_schema for one schema and one instance file: 0 valid, 1 invalid, 2 cannot decide, -1 did not run
    int runChecker(const fs::path &schema, const fs::path &instance) {
        mi::SDriverOptions o;
        o.argv = {g_checker, schema.string(), instance.string()};
        o.timeLimit = 30;
        mi::CDriver driver(o);
        const mi::SDriverResult r = driver.run();
        return r.started && r.exited && !r.timedOut ? r.status : -1;
    }

    // One field to rename: the objects on the way (a key, or "#i" for an array item) and the field's name
    struct STarget {
            std::vector<std::string> path;
            std::string name;
    };

    bool sameValue(const SJson &a, const SJson &b) {
        if (a.kind != b.kind)
            return false;
        if (a.kind == SJson::EKind::Boolean)
            return a.flag == b.flag;
        return a.text == b.text;
    }

    // A branch of `oneOf` applies to an instance when every const and every enum the branch states about a property holds
    bool branchApplies(const SJson &branch, const SJson &instance) {
        const SJson *props = branch.find("properties");
        if (props == nullptr)
            return true;
        for (const auto &p : props->members) {
            const SJson *c = p.second.find("const");
            const SJson *e = p.second.find("enum");
            if (c == nullptr && e == nullptr)
                continue;
            const SJson *value = instance.find(p.first);
            if (value == nullptr)
                return false;
            if (c != nullptr && !sameValue(*c, *value))
                return false;
            if (e != nullptr) {
                bool in = false;
                for (const SJson &item : e->items)
                    in = in || sameValue(item, *value);
                if (!in)
                    return false;
            }
        }
        return true;
    }

    // The schemas that apply to an object: the schema itself and the oneOf branches that apply to it
    std::vector<const SJson *> applying(const SJson &schema, const SJson &instance) {
        std::vector<const SJson *> list{&schema};
        if (const SJson *one = schema.find("oneOf"))
            for (const SJson &branch : one->items)
                if (branchApplies(branch, instance))
                    list.push_back(&branch);
        return list;
    }

    void collect(const SJson &schema, const SJson &instance, std::vector<std::string> path, std::vector<STarget> &out, std::vector<std::string> &missing) {
        if (instance.kind == SJson::EKind::Object) {
            const std::vector<const SJson *> list = applying(schema, instance);
            std::set<std::string> required;
            for (const SJson *s : list)
                if (const SJson *r = s->find("required"))
                    for (const SJson &n : r->items)
                        required.insert(n.text);
            for (const std::string &name : required) {
                if (instance.find(name) != nullptr)
                    out.push_back({path, name});
                else
                    missing.push_back(name);
            }
            for (const auto &member : instance.members)
                for (const SJson *s : list)
                    if (const SJson *props = s->find("properties"))
                        if (const SJson *sub = props->find(member.first)) {
                            std::vector<std::string> deeper = path;
                            deeper.push_back(member.first);
                            collect(*sub, member.second, deeper, out, missing);
                        }
        }
        else if (instance.kind == SJson::EKind::Array) {
            if (const SJson *items = schema.find("items"))
                for (size_t i = 0; i < instance.items.size(); i++) {
                    std::vector<std::string> deeper = path;
                    deeper.push_back("#" + std::to_string(i));
                    collect(*items, instance.items[i], deeper, out, missing);
                }
        }
    }

    SJson *descend(SJson &root, const std::vector<std::string> &path) {
        SJson *at = &root;
        for (const std::string &step : path) {
            if (step[0] == '#') {
                const size_t i = std::stoul(step.substr(1));
                if (at->kind != SJson::EKind::Array || i >= at->items.size())
                    return nullptr;
                at = &at->items[i];
            }
            else {
                SJson *next = nullptr;
                for (auto &member : at->members)
                    if (member.first == step)
                        next = &member.second;
                if (next == nullptr)
                    return nullptr;
                at = next;
            }
        }
        return at;
    }

    // One case: an instance file against a schema file
    int g_mutations = 0;
    void runCase(const fs::path &schemaPath, const fs::path &instancePath, const std::string &label, size_t *mutationCount = nullptr) {
        check(fileExists(instancePath), label + ": the instance file exists");
        if (!fileExists(instancePath))
            return;
        SJson schema, instance;
        try {
            schema = mi::parseJson(readFile(schemaPath));
            instance = mi::parseJson(readFile(instancePath));
        }
        catch (const std::exception &e) {
            check(false, label + ": the schema and the instance parse: " + e.what());
            return;
        }
        checkEq(runChecker(schemaPath, instancePath), 0, label + ": the unchanged instance is valid");

        std::vector<STarget> targets;
        std::vector<std::string> missing;
        collect(schema, instance, {}, targets, missing);
        check(missing.empty(), label + ": the instance has every required field (missing: " + (missing.empty() ? std::string() : missing[0]) + ")");
        check(!targets.empty(), label + ": the schema requires fields of this instance");

        int n = 0;
        for (const STarget &t : targets) {
            SJson copy = instance;
            SJson *holder = descend(copy, t.path);
            bool renamed = false;
            if (holder != nullptr)
                for (auto &member : holder->members)
                    if (!renamed && member.first == t.name) {
                        member.first = t.name + "_renamed";
                        renamed = true;
                    }
            std::string where;
            for (const std::string &step : t.path)
                where += step + "/";
            const std::string what = label + ": " + where + t.name + " renamed";
            check(renamed, what + ": the field was found");
            if (!renamed)
                continue;
            const fs::path file = g_work / (label + "." + std::to_string(n++) + ".json");
            std::ofstream(file, std::ios::binary) << mi::dumpJson(copy) << "\n";
            checkEq(runChecker(schemaPath, file), 1, what + " is refused (status 1)");
            g_mutations++;
        }
        if (mutationCount != nullptr)
            *mutationCount = targets.size();
    }

} // namespace

int main(int argc, char **argv) {
    if (argc != 7) {
        std::cerr << "usage: test_schema_mutation <mi_schema> <work dir> <instances dir> <events.schema.json> <capabilities.schema.json> <sloinfo.schema.json>\n";
        return 2;
    }
    g_checker = argv[1];
    g_work = argv[2];
    const fs::path instances = argv[3];
    const fs::path eventsSchema = argv[4], capabilitiesSchema = argv[5], sloinfoSchema = argv[6];
    clearDirectory(g_work);

    // every event kind the schema lists has an instance and is mutated
    SJson events;
    try {
        events = mi::parseJson(readFile(eventsSchema));
    }
    catch (const std::exception &e) {
        std::cout << "the events schema does not parse: " << e.what() << "\n";
        return 1;
    }
    const SJson *branches = events.find("oneOf");
    check(branches != nullptr && branches->items.size() == 7, "the events schema has seven event kinds");
    std::set<std::string> kinds;
    if (branches != nullptr)
        for (const SJson &b : branches->items)
            if (const SJson *props = b.find("properties"))
                if (const SJson *type = props->find("type"))
                    if (const SJson *c = type->find("const"))
                        kinds.insert(c->text);
    checkEq(kinds.size(), 7, "seven kinds of event have a type const");
    size_t statsMutations = 0;
    for (const std::string &kind : kinds) {
        size_t count = 0;
        runCase(eventsSchema, instances / (kind + ".json"), kind, &count);
        if (kind == "stats")
            statsMutations = count;
    }

    // the 64 names of values.required are 64 of the mutations of `stats`, every one
    {
        size_t required = 0;
        if (branches != nullptr)
            for (const SJson &b : branches->items)
                if (const SJson *props = b.find("properties"))
                    if (const SJson *type = props->find("type"))
                        if (const SJson *c = type->find("const"); c != nullptr && c->text == "stats")
                            if (const SJson *values = props->find("values"))
                                if (const SJson *r = values->find("required"))
                                    required = r->items.size();
        check(required >= 64, "values.required lists at least the 64 quantities (" + std::to_string(required) + ")");
        // type, index, frame, values, and every name of values.required
        checkEq(statsMutations, 4 + required, "stats: every required field and every name of values.required is mutated");
    }

    runCase(capabilitiesSchema, instances / "capabilities.json", "capabilities");
    runCase(sloinfoSchema, instances / "shader-rslo.json", "shader-rslo");
    runCase(sloinfoSchema, instances / "shader-slo.json", "shader-slo");
    runCase(sloinfoSchema, instances / "shader-notfound.json", "shader-notfound");

    check(g_mutations >= 150, "at least 150 renamed fields were refused (" + std::to_string(g_mutations) + ")");
    return finish("MachineInterface_SchemaMutation", 300);
}
