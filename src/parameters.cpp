#include "voicecontrol/parameters.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>

namespace vc {

Param::Param(std::shared_ptr<const ParamType> type) : type_(std::move(type)) {
    if (!type_) throw std::invalid_argument("paramètre sans type");
}

namespace detail {

std::vector<std::vector<std::vector<std::string>>> tokenizeForms(const std::vector<std::vector<std::string>>& forms) {
    std::vector<std::vector<std::vector<std::string>>> out;
    for (const auto& entry : forms) {
        std::vector<std::vector<std::string>> e;
        for (const auto& f : entry) {
            auto t = tokenize(f);
            if (t.empty()) throw std::invalid_argument("forme vide dans une liste de mots");
            e.push_back(std::move(t));
        }
        out.push_back(std::move(e));
    }
    return out;
}

std::optional<std::pair<std::size_t, std::size_t>> longestForm(
    const std::vector<std::vector<std::vector<std::string>>>& forms, const std::vector<std::string>& words,
    std::size_t pos) {
    std::optional<std::pair<std::size_t, std::size_t>> best;
    for (std::size_t i = 0; i < forms.size(); ++i)
        for (const auto& f : forms[i]) {
            if (pos + f.size() > words.size() ||
                !std::equal(f.begin(), f.end(), words.begin() + static_cast<std::ptrdiff_t>(pos)))
                continue;
            const std::size_t end = pos + f.size();
            if (!best || end > best->second) best = {{i, end}};
        }
    return best;
}

} // namespace detail

// =============================================================================
// Nombres français
// =============================================================================
namespace {

const std::map<std::string, long long>& numberWords() {
    static const std::map<std::string, long long> words = {
        {"zéro", 0},       {"zero", 0},      {"un", 1},          {"une", 1},       {"deux", 2},
        {"trois", 3},      {"quatre", 4},    {"cinq", 5},        {"six", 6},       {"sept", 7},
        {"huit", 8},       {"neuf", 9},      {"dix", 10},        {"onze", 11},     {"douze", 12},
        {"treize", 13},    {"quatorze", 14}, {"quinze", 15},     {"seize", 16},    {"vingt", 20},
        {"vingts", 20},    {"trente", 30},   {"quarante", 40},   {"cinquante", 50}, {"soixante", 60},
        {"cent", 100},     {"cents", 100},   {"mille", 1000},    {"million", 1000000},
        {"millions", 1000000},
    };
    return words;
}

std::vector<std::string> splitHyphens(const std::string& token) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : token) {
        if (c == '-') {
            if (!cur.empty()) parts.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) parts.push_back(cur);
    return parts;
}

/// Construit un cardinal mot par mot, en n'acceptant que les enchaînements
/// valides : « vingt trois » = 23, mais « trois cinq » s'arrête à 3.
class CardinalBuilder {
public:
    bool add(const std::string& word) {
        auto it = numberWords().find(word);
        if (it == numberWords().end()) return false;
        const long long v = it->second;
        const long long low = current_ % 100;   // dizaines et unités du groupe en cours
        if (v == 0) {                            // « zéro » : seul
            if (any_) return false;
            zero_ = any_ = true;
            return true;
        }
        if (zero_) return false;
        if (v < 10) {                            // unité : après rien, une dizaine, cent, mille
            if (low % 10 != 0) return false;
            current_ += v;
            lastUnit_ = v;
        } else if (v < 20) {                     // dix..seize : après rien, soixante, quatre-vingt
            if (!(low == 0 || low == 60 || low == 80)) return false;
            current_ += v;
            lastUnit_ = 0;
        } else if (v < 100) {                    // vingt..soixante
            if (v == 20 && low == 4 && lastUnit_ == 4) {   // quatre-vingt
                current_ += 76;
            } else {
                if (low != 0) return false;
                current_ += v;
            }
            lastUnit_ = 0;
        } else if (v == 100) {
            if (current_ >= 100) return false;
            current_ = (current_ == 0 ? 1 : current_) * 100;
            lastUnit_ = 0;
        } else if (v == 1000) {
            if (thousands_) return false;
            total_ += (current_ == 0 ? 1 : current_) * 1000;
            current_ = 0;
            thousands_ = true;
            lastUnit_ = 0;
        } else {                                 // million
            if (millions_ || thousands_) return false;
            total_ += (current_ == 0 ? 1 : current_) * 1000000;
            current_ = 0;
            millions_ = true;
            lastUnit_ = 0;
        }
        any_ = true;
        return true;
    }

    /// « vingt et un », « soixante et onze »
    bool canTakeEt() const {
        const long long low = current_ % 100;
        return any_ && !zero_ && low >= 20 && low <= 60 && low % 10 == 0;
    }
    bool any() const { return any_; }
    long long value() const { return total_ + current_; }

private:
    long long total_ = 0, current_ = 0, lastUnit_ = 0;
    bool any_ = false, zero_ = false, thousands_ = false, millions_ = false;
};

/// Cardinal en lettres à words[pos] : (valeur, position qui suit).
std::optional<std::pair<long long, std::size_t>> readCardinal(const std::vector<std::string>& words, std::size_t pos) {
    CardinalBuilder b;
    std::size_t end = pos;
    for (std::size_t t = pos; t < words.size(); ++t) {
        const auto parts = splitHyphens(words[t]);
        CardinalBuilder save = b;
        bool ok = !parts.empty();
        bool numeric = false;
        for (std::size_t j = 0; ok && j < parts.size(); ++j) {
            if (parts[j] == "et") {
                // « et » doit être suivi de un / une / onze (dans ce mot ou le suivant)
                std::string next;
                if (j + 1 < parts.size()) next = parts[j + 1];
                else if (t + 1 < words.size() && !splitHyphens(words[t + 1]).empty()) next = splitHyphens(words[t + 1])[0];
                ok = b.canTakeEt() && (next == "un" || next == "une" || next == "onze");
                continue;
            }
            ok = b.add(parts[j]);
            numeric = numeric || ok;
        }
        if (!ok) {
            b = save;
            break;
        }
        if (numeric) end = t + 1;   // un « et » seul ne compte que si un nombre le suit
    }
    if (!b.any() || end == pos) return std::nullopt;
    return {{b.value(), end}};
}

/// « 42 », « -3 », « 2.5 », « 2,5 »
std::optional<std::pair<double, bool>> parseDigits(const std::string& token) {
    std::string s = token;
    bool hasDigit = false, isInteger = true;
    for (std::size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c >= '0' && c <= '9') {
            hasDigit = true;
        } else if ((c == '.' || c == ',') && i > 0 && isInteger) {
            s[i] = '.';
            isInteger = false;
        } else if (!(c == '-' && i == 0)) {
            return std::nullopt;
        }
    }
    if (!hasDigit) return std::nullopt;
    char* endPtr = nullptr;
    const double v = std::strtod(s.c_str(), &endPtr);
    if (endPtr != s.c_str() + s.size()) return std::nullopt;
    return {{v, isInteger}};
}

const std::vector<std::string>& unitNames() {   // 0..16
    static const std::vector<std::string> names = {"zéro", "un",       "deux",     "trois",  "quatre", "cinq",
                                                   "six",  "sept",     "huit",     "neuf",   "dix",    "onze",
                                                   "douze", "treize",  "quatorze", "quinze", "seize"};
    return names;
}

/// 0..99 en toutes lettres, avec traits d'union (« soixante-et-onze »).
std::string hyphenated(int n) {
    static const char* tens[] = {"", "", "vingt", "trente", "quarante", "cinquante", "soixante"};
    if (n <= 16) return unitNames()[static_cast<std::size_t>(n)];
    if (n < 20) return "dix-" + unitNames()[static_cast<std::size_t>(n - 10)];
    if (n < 70) {
        const int t = n / 10, u = n % 10;
        if (u == 0) return tens[t];
        return std::string(tens[t]) + (u == 1 ? "-et-un" : "-" + unitNames()[static_cast<std::size_t>(u)]);
    }
    if (n < 80) return n == 71 ? "soixante-et-onze" : "soixante-" + hyphenated(n - 60);
    if (n == 80) return "quatre-vingts";
    return "quatre-vingt-" + hyphenated(n - 80);
}

// --- Ordinaux ----------------------------------------------------------------

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

/// « deuxième » -> « deux », « cinquième » -> « cinq », « premier » -> « un »
std::optional<std::string> ordinalToCardinal(const std::string& part) {
    if (part == "premier" || part == "première" || part == "premiere") return std::string("un");
    if (part == "second" || part == "seconde") return std::string("deux");
    std::string base;
    if (endsWith(part, "ième")) base = part.substr(0, part.size() - std::string("ième").size());
    else if (endsWith(part, "ieme")) base = part.substr(0, part.size() - 4);
    else return std::nullopt;
    if (base == "cinqu") return std::string("cinq");
    if (base == "neuv") return std::string("neuf");
    if (numberWords().count(base + "e")) return base + "e";
    if (numberWords().count(base)) return base;
    return std::nullopt;
}

std::string cardinalToOrdinal(const std::string& w) {
    if (w == "cinq") return "cinquième";
    if (w == "neuf") return "neuvième";
    if (!w.empty() && w.back() == 'e') return w.substr(0, w.size() - 1) + "ième";
    return w + "ième";
}

std::optional<std::pair<long long, std::size_t>> readOrdinal(const std::vector<std::string>& words, std::size_t pos) {
    if (pos >= words.size()) return std::nullopt;
    // En chiffres : 1er, 1re, 2e, 3ème...
    {
        const std::string& w = words[pos];
        std::size_t i = 0;
        while (i < w.size() && w[i] >= '0' && w[i] <= '9') ++i;
        if (i > 0) {
            const std::string suffix = w.substr(i);
            if (suffix == "er" || suffix == "re" || suffix == "e" || suffix == "ème" || suffix == "eme" ||
                suffix == "ième" || suffix == "ieme")
                return {{std::atoll(w.substr(0, i).c_str()), pos + 1}};
            return std::nullopt;
        }
    }
    // En lettres : des mots cardinaux, puis un ordinal (« vingt et unième »)
    for (std::size_t k = pos; k < words.size(); ++k) {
        auto parts = splitHyphens(words[k]);
        if (parts.empty()) return std::nullopt;
        if (auto card = ordinalToCardinal(parts.back())) {
            std::vector<std::string> copy(words.begin() + static_cast<std::ptrdiff_t>(pos),
                                          words.begin() + static_cast<std::ptrdiff_t>(k + 1));
            parts.back() = *card;
            std::string joined;
            for (const auto& p : parts) joined += (joined.empty() ? "" : "-") + p;
            copy.back() = joined;
            auto c = readCardinal(copy, 0);
            if (!c || c->second != copy.size()) return std::nullopt;
            return {{c->first, k + 1}};
        }
        for (const auto& p : parts)
            if (p != "et" && !numberWords().count(p)) return std::nullopt;
    }
    return std::nullopt;
}

// =============================================================================
// Types fournis
// =============================================================================

std::string bounds(double min, double max, bool integer) {
    const bool lo = integer ? min > static_cast<double>(LLONG_MIN) : std::isfinite(min);
    const bool hi = integer ? max < static_cast<double>(LLONG_MAX) : std::isfinite(max);
    if (!lo && !hi) return "";
    auto fmt = [integer](double v) {
        if (integer) return std::to_string(static_cast<long long>(v));
        std::string s = std::to_string(v);
        s.erase(s.find_last_not_of('0') + 1);
        if (!s.empty() && s.back() == '.') s.pop_back();
        return s;
    };
    return " " + (lo ? fmt(min) : std::string("*")) + ".." + (hi ? fmt(max) : std::string("*"));
}

class NumberType : public ParamType {
public:
    NumberType(bool integer, double min, double max) : integer_(integer), min_(min), max_(max) {
        if (min > max) throw std::invalid_argument("paramètre nombre : min > max");
    }
    std::string name() const override {
        return (integer_ ? "entier" : "décimal") + bounds(min_, max_, integer_);
    }
    std::type_index valueType() const override { return integer_ ? typeid(long long) : typeid(double); }
    std::optional<ParamValue> read(const std::vector<std::string>& words, std::size_t pos) const override {
        auto n = readNumber(words, pos);
        if (!n) return std::nullopt;
        const bool valid = (!integer_ || n->isInteger) && n->value >= min_ && n->value <= max_;
        std::any value = integer_ ? std::any(static_cast<long long>(std::llround(n->value))) : std::any(n->value);
        return ParamValue{std::move(value), n->end, valid};
    }
    std::vector<std::string> phrases() const override { return numberPhrases(); }

private:
    bool integer_;
    double min_, max_;
};

class DurationType : public ParamType {
public:
    std::string name() const override { return "durée"; }
    std::type_index valueType() const override { return typeid(std::chrono::milliseconds); }
    std::optional<ParamValue> read(const std::vector<std::string>& words, std::size_t pos) const override {
        auto n = readNumber(words, pos);
        if (!n || n->end >= words.size()) return std::nullopt;
        auto unit = units().find(words[n->end]);
        if (unit == units().end()) return std::nullopt;
        double ms = n->value * static_cast<double>(unit->second);
        std::size_t end = n->end + 1;
        if (end + 1 < words.size() && words[end] == "et" && (words[end + 1] == "demie" || words[end + 1] == "demi")) {
            ms += 0.5 * static_cast<double>(unit->second);
            end += 2;
        }
        return ParamValue{std::chrono::milliseconds(std::llround(ms)), end, n->value >= 0};
    }
    std::vector<std::string> phrases() const override {
        auto p = numberPhrases();
        for (const auto& [w, _] : units()) p.push_back(w);
        p.insert(p.end(), {"demie", "demi"});
        return p;
    }

private:
    static const std::map<std::string, long long>& units() {
        static const std::map<std::string, long long> u = {
            {"milliseconde", 1}, {"millisecondes", 1}, {"seconde", 1000},      {"secondes", 1000},
            {"minute", 60000},   {"minutes", 60000},   {"heure", 3600000},     {"heures", 3600000},
        };
        return u;
    }
};

class OrdinalType : public ParamType {
public:
    OrdinalType(long long min, long long max) : min_(min), max_(max) {
        if (min > max) throw std::invalid_argument("paramètre ordinal : min > max");
    }
    std::string name() const override {
        return "ordinal" + bounds(static_cast<double>(min_), static_cast<double>(max_), true);
    }
    std::type_index valueType() const override { return typeid(long long); }
    std::optional<ParamValue> read(const std::vector<std::string>& words, std::size_t pos) const override {
        auto o = readOrdinal(words, pos);
        if (!o) return std::nullopt;
        return ParamValue{o->first, o->second, o->first >= min_ && o->first <= max_};
    }
    std::vector<std::string> phrases() const override {
        std::vector<std::string> p = numberPhrases();
        p.insert(p.end(), {"premier", "première", "second", "seconde", "unième"});
        for (const auto& [w, v] : numberWords())
            if (v >= 2 && w != "vingts" && w != "cents" && w != "millions" && w != "une") p.push_back(cardinalToOrdinal(w));
        return p;
    }

private:
    long long min_, max_;
};

} // namespace

// =============================================================================
// API
// =============================================================================

std::optional<NumberRead> readNumber(const std::vector<std::string>& words, std::size_t pos) {
    if (pos >= words.size()) return std::nullopt;
    if (auto d = parseDigits(words[pos])) return NumberRead{d->first, d->second, pos + 1};

    bool negative = false;
    std::size_t i = pos;
    if (words[i] == "moins") {
        negative = true;
        if (++i >= words.size()) return std::nullopt;
        if (auto d = parseDigits(words[i])) return NumberRead{-d->first, d->second, i + 1};
    }
    auto c = readCardinal(words, i);
    if (!c) return std::nullopt;
    double value = static_cast<double>(c->first);
    bool isInteger = true;
    std::size_t end = c->second;

    // Partie décimale : « trois virgule cinq », « un virgule zéro cinq »
    if (end < words.size() && words[end] == "virgule") {
        std::size_t j = end + 1;
        int zeros = 0;
        while (j < words.size() && (words[j] == "zéro" || words[j] == "zero")) {
            ++zeros;
            ++j;
        }
        auto f = readCardinal(words, j);
        if (f && f->first > 0) {
            const int digits = static_cast<int>(std::to_string(f->first).size());
            value += static_cast<double>(f->first) / std::pow(10.0, zeros + digits);
            end = f->second;
            isInteger = false;
        } else if (zeros > 0) {
            end = j;
            isInteger = false;
        }
    }
    return NumberRead{negative ? -value : value, isInteger, end};
}

std::vector<std::string> numberPhrases() {
    std::vector<std::string> p;
    for (const auto& [w, _] : numberWords()) p.push_back(w);
    p.insert(p.end(), {"et", "virgule", "moins"});
    for (int n = 17; n < 100; ++n) {
        const std::string h = hyphenated(n);
        if (h.find('-') != std::string::npos) p.push_back(h);
    }
    p.push_back("quatre-vingt");
    return p;
}

Param integer(long long min, long long max) {
    return Param(std::make_shared<NumberType>(true, static_cast<double>(min), static_cast<double>(max)));
}

Param decimal(double min, double max) { return Param(std::make_shared<NumberType>(false, min, max)); }

Param character() {
    static const std::vector<std::pair<char, std::vector<std::string>>> letters = {
        {'a', {"a"}},           {'b', {"b", "bé"}},          {'c', {"c", "cé"}},     {'d', {"d", "dé"}},
        {'e', {"e"}},           {'f', {"f", "effe"}},        {'g', {"g", "gé"}},     {'h', {"h", "ache"}},
        {'i', {"i"}},           {'j', {"j", "ji"}},          {'k', {"k", "ka"}},     {'l', {"l", "elle"}},
        {'m', {"m", "emme"}},   {'n', {"n", "enne"}},        {'o', {"o"}},           {'p', {"p", "pé"}},
        {'q', {"q", "qu", "ku"}}, {'r', {"r", "erre"}},      {'s', {"s", "esse"}},   {'t', {"t", "té"}},
        {'u', {"u"}},           {'v', {"v", "vé"}},          {'w', {"w", "double vé"}}, {'x', {"x", "ixe", "iks"}},
        {'y', {"y", "i grec"}}, {'z', {"z", "zède"}},
    };
    std::vector<std::pair<std::vector<std::string>, char>> entries;
    for (const auto& [c, forms] : letters) entries.push_back({forms, c});
    return Param(std::make_shared<detail::OneOfType<char>>(std::move(entries), "caractère"));
}

Param oneOf(std::vector<std::string> words) {
    std::vector<std::pair<std::vector<std::string>, std::string>> entries;
    for (auto& w : words) entries.push_back({{w}, w});
    return Param(std::make_shared<detail::OneOfType<std::string>>(std::move(entries), "mot"));
}

Param boolean(std::vector<std::string> trueForms, std::vector<std::string> falseForms) {
    return Param(std::make_shared<detail::OneOfType<bool>>(
        std::vector<std::pair<std::vector<std::string>, bool>>{{std::move(trueForms), true},
                                                               {std::move(falseForms), false}},
        "booléen"));
}

Param duration() { return Param(std::make_shared<DurationType>()); }

Param ordinal(long long min, long long max) { return Param(std::make_shared<OrdinalType>(min, max)); }

} // namespace vc
