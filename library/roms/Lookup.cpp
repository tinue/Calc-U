#include "roms/Lookup.hpp"
#include <algorithm>
#include <cctype>
#include <utility>

namespace calcu::roms {

// The only maker of a RomSet.
struct RomSetMaker {
    static std::shared_ptr<RomSet> make() { return std::shared_ptr<RomSet>(new RomSet()); }
    static void add(RomSet& s, const std::string& name, std::vector<std::uint8_t> bytes) {
        s.names_.push_back(name);
        s.files_.emplace(name, std::move(bytes));
    }
    static void remove(RomSet& s, const std::string& name) {
        std::erase(s.names_, name);
        s.files_.erase(name);
    }
};

namespace {

const char* unitName(machine::ContentUnit u) {
    switch (u) {
    case machine::ContentUnit::Bytes: return "bytes";
    case machine::ContentUnit::Words: return "words";
    case machine::ContentUnit::Rows:  return "rows";
    }
    return "";
}

std::string amountText(std::uint64_t n, machine::ContentUnit u) { return std::to_string(n) + " " + unitName(u); }

const machine::ModelId* modelOf(const NeededBy& n) { return std::get_if<machine::ModelId>(&n.who); }

// "A", "A and B", "A, B and C".
std::string listText(const std::vector<std::string>& items) {
    std::string s;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i) s += i + 1 == items.size() ? " and " : ", ";
        s += items[i];
    }
    return s;
}

// The users of `full` whose files are all good; the models among the others
// with the files they lack.
void whoRuns(const FullSet& full, const std::vector<FileProblem>& problems, LookupResult& result) {
    for (const NeededBy& who : full.users) {
        std::vector<std::string> lacks;
        for (const FileProblem& p : problems)
            if (std::find(p.neededBy.begin(), p.neededBy.end(), who) != p.neededBy.end()) lacks.push_back(p.fileName);
        if (lacks.empty()) result.runnable.users.push_back(who);
        else if (modelOf(who)) result.missing.cannotRun.push_back({who, std::move(lacks)});
    }
    result.missing.runs = result.runnable.models();
}

} // namespace

bool Runnable::model(const machine::ModelId& m) const {
    auto isIt = [&](const NeededBy& n) {
        const machine::ModelId* id = modelOf(n);
        return id && *id == m;
    };
    return std::any_of(users.begin(), users.end(), isIt) || std::none_of(known.begin(), known.end(), isIt);
}

bool Runnable::model(const machine::ModelId& m, const std::optional<machine::VariantId>& v) const {
    const NeededBy who{m, v};
    return std::find(users.begin(), users.end(), who) != users.end() ||
           std::find(known.begin(), known.end(), who) == known.end();
}

bool Runnable::peripheral(const machine::PeripheralId& p, const std::optional<machine::VariantId>& v) const {
    const NeededBy who{p, v};
    return std::find(users.begin(), users.end(), who) != users.end() ||
           std::find(known.begin(), known.end(), who) == known.end();
}

std::vector<machine::ModelId> Runnable::models() const {
    std::vector<machine::ModelId> out;
    for (const NeededBy& n : users)
        if (const machine::ModelId* id = modelOf(n); id && std::find(out.begin(), out.end(), *id) == out.end())
            out.push_back(*id);
    return out;
}

LookupResult lookUp(const FullSet& full, const Bundle& bundle, const ProductRomReader* reader, RomPolicy policy) {
    LookupResult result;
    result.missing.where = bundle.where();
    result.missing.policy = policy;
    result.runnable.known = full.users;
    auto& problems = result.missing.files;
    auto set = RomSetMaker::make();

    for (const auto& f : full.files) {
        const auto& e = f.entry;
        auto problem = [&](Problem p, std::string detail) { problems.push_back({e.fileName, p, std::move(detail), f.neededBy}); };
        if (std::find(full.catalogueErrors.begin(), full.catalogueErrors.end(), e.fileName) != full.catalogueErrors.end()) {
            problem(Problem::Catalogue, "two ROM entries of this name differ");
            continue;
        }
        std::string why;
        auto bytes = bundle.read(e.fileName, &why);
        if (!bytes) {
            if (!why.empty()) problem(Problem::Unreadable, std::move(why));
            else problem(Problem::Missing, {});
            continue;
        }
        if (e.encoding == machine::RomEncoding::Binary) {
            if (e.unit != machine::ContentUnit::Bytes || bytes->size() != e.decodedAmount) {
                problem(Problem::WrongAmount, amountText(bytes->size(), machine::ContentUnit::Bytes) + ", expected " +
                                                  amountText(e.decodedAmount, e.unit));
                continue;
            }
        } else {
            if (!reader) {
                problem(Problem::Unreadable, "no reader for a text ROM file");
                continue;
            }
            auto d = reader->decode(e, *bytes);
            if (!d.error.empty()) {
                problem(Problem::Unreadable, d.error);
                continue;
            }
            if (d.amount != e.decodedAmount) {
                problem(Problem::WrongAmount,
                        "yields " + amountText(d.amount, e.unit) + ", expected " + amountText(e.decodedAmount, e.unit));
                continue;
            }
        }
        RomSetMaker::add(*set, e.fileName, std::move(*bytes));
    }

    auto fillNeededBy = [&](std::vector<FileProblem>& found) {
        for (auto& p : found) {
            if (!p.neededBy.empty()) continue;
            for (const auto& f : full.files)
                if (f.entry.fileName == p.fileName) p.neededBy = f.neededBy;
        }
    };
    if (policy == RomPolicy::AllOrNothing) {
        if (problems.empty() && reader) {
            problems = reader->checkSet(*set);
            fillNeededBy(problems);
        }
        if (problems.empty()) {
            result.set = std::move(set);
            result.runnable.users = full.users;
        }
        return result;
    }

    // PerModel: the product's checks over the good files; a file they find
    // bad leaves the set like one that failed its own check.
    if (reader) {
        std::vector<FileProblem> found = reader->checkSet(*set);
        fillNeededBy(found);
        for (auto& p : found) {
            if (set->bytes(p.fileName)) RomSetMaker::remove(*set, p.fileName);
            problems.push_back(std::move(p));
        }
    }
    whoRuns(full, problems, result);
    if (!result.missing.runs.empty()) result.set = std::move(set);
    else result.runnable.users.clear();   // without a model nothing runs, a peripheral neither
    return result;
}

std::vector<std::string> filesMissingFor(const RomsMissing& m,
                                         const std::variant<machine::ModelId, machine::PeripheralId>& who,
                                         const std::optional<machine::VariantId>& variant) {
    std::vector<std::string> out;
    for (const FileProblem& p : m.files)
        if (std::any_of(p.neededBy.begin(), p.neededBy.end(),
                        [&](const NeededBy& n) { return n.who == who && (!variant || n.variant == variant); }))
            out.push_back(p.fileName);
    return out;
}

namespace {

// "missing", "wrong size (16383 bytes, expected 16384 bytes)".
std::string problemText(const FileProblem& f) {
    std::string s;
    switch (f.problem) {
    case Problem::Missing:      s = "missing"; break;
    case Problem::WrongAmount:  s = "wrong size"; break;
    case Problem::Unreadable:   s = "cannot be read"; break;
    case Problem::ProductCheck: s = "fails its check"; break;
    case Problem::Catalogue:    s = "listed twice in different forms"; break;
    }
    if (!f.detail.empty()) s += " (" + f.detail + ")";
    return s;
}

// "the A", "the A and the B", "the A, the B and the C".
std::string theList(const std::vector<std::string>& names) {
    std::vector<std::string> items;
    for (const auto& n : names) items.push_back("the " + n);
    return listText(items);
}

std::string cannotStart(const TextFor& t) { return t.product.empty() ? "Cannot start" : t.product + " cannot start"; }

bool shown(const TextFor& t, const NeededBy& n) {
    const machine::ModelId* id = modelOf(n);
    return !id || !t.shows || t.shows(*id);
}

// Who needs which of the missing or bad files: the models the host shows
// that cannot run, then the peripherals, each once; those that need the
// same files are one group.
struct Group {
    std::vector<std::string> names;   // none: files nobody is known to need
    std::vector<std::string> files;
};

std::vector<Group> groupsOf(const RomsMissing& m, const TextFor& t) {
    std::vector<std::pair<std::string, std::vector<std::string>>> needs;
    for (const CannotRun& c : m.cannotRun)
        if (shown(t, c.who)) needs.emplace_back(describe(c.who), c.files);
    std::vector<NeededBy> others;
    for (const FileProblem& f : m.files)
        for (const NeededBy& n : f.neededBy)
            if (!modelOf(n) && std::find(others.begin(), others.end(), n) == others.end()) others.push_back(n);
    for (const NeededBy& n : others) {
        std::vector<std::string> files;
        for (const FileProblem& f : m.files)
            if (std::find(f.neededBy.begin(), f.neededBy.end(), n) != f.neededBy.end()) files.push_back(f.fileName);
        needs.emplace_back(describe(n), std::move(files));
    }
    std::vector<Group> groups;
    for (auto& [name, files] : needs) {
        auto same = std::find_if(groups.begin(), groups.end(), [&](const Group& g) { return g.files == files; });
        if (same != groups.end()) same->names.push_back(name);
        else groups.push_back({{name}, std::move(files)});
    }
    // A product's check may name a file outside the full set.
    std::vector<std::string> unclaimed;
    for (const FileProblem& f : m.files)
        if (f.neededBy.empty()) unclaimed.push_back(f.fileName);
    if (!unclaimed.empty()) groups.push_back({{}, std::move(unclaimed)});
    return groups;
}

const FileProblem* problemNamed(const RomsMissing& m, const std::string& name) {
    for (const FileProblem& f : m.files)
        if (f.fileName == name) return &f;
    return nullptr;
}

} // namespace

std::string describe(const RomsMissing& m, const TextFor& t) {
    if (m.policy == RomPolicy::AllOrNothing) {
        std::string s = cannotStart(t) + ": " +
                        (m.files.size() == 1 ? std::string("1 ROM file is missing or bad:\n")
                                             : std::to_string(m.files.size()) + " ROM files are missing or bad:\n");
        for (const auto& f : m.files) {
            s += "  " + f.fileName + ": " + problemText(f);
            if (!f.neededBy.empty()) {
                s += "; needed by ";
                for (std::size_t i = 0; i < f.neededBy.size(); ++i) s += (i ? ", " : "") + describe(f.neededBy[i]);
            }
            s += "\n";
        }
        return s + "Looked in: " + m.where +
               "\nThe full set of ROM files is needed; no machine starts without it. In a local build, run the "
               "product's roms/fetch_roms.sh to fetch them, then build again.";
    }
    std::vector<std::string> runs;
    for (const auto& r : m.runs)
        if (shown(t, NeededBy{r, std::nullopt})) runs.push_back(r.value);
    std::string s;
    if (runs.empty()) {
        s = cannotStart(t) + ": no model has all its ROM files.\n";
    } else {
        const bool every =
            std::none_of(m.cannotRun.begin(), m.cannotRun.end(), [&](const CannotRun& c) { return shown(t, c.who); });
        s = "Some ROM files are missing or bad; " + (every ? std::string("every model") : theList(runs)) + " can run.\n";
    }
    for (const Group& g : groupsOf(m, t)) {
        std::string head = g.names.empty() ? std::string("Also missing or bad")
                                           : theList(g.names) + (g.names.size() == 1 ? " needs" : " need");
        head[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(head[0])));
        s += "\n" + head + ":\n";
        for (const std::string& name : g.files)
            if (const FileProblem* f = problemNamed(m, name)) s += "  " + name + "  " + problemText(*f) + "\n";
    }
    return s + "\nLooked in: " + m.where +
           "\nIn a local build, run the product's roms/fetch_roms.sh\nto fetch them, then build again.";
}

} // namespace calcu::roms
