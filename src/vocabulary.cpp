#include "voicecontrol/vocabulary.hpp"

#include <algorithm>
#include <set>
#include <sstream>
#include <stdexcept>

namespace vc {

// ---------------------------------------------------------------------------
// Utilitaires texte
// ---------------------------------------------------------------------------
std::string normalize(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool pendingSpace = false;
    auto isDigit = [](char ch) { return ch >= '0' && ch <= '9'; };
    for (std::size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        // Séparateur décimal entre deux chiffres (« 2,5 », « 2.5 ») : conservé.
        const bool decimalSeparator = (c == ',' || c == '.') && !pendingSpace && !out.empty() &&
                                      isDigit(out.back()) && i + 1 < text.size() && isDigit(text[i + 1]);
        if (!decimalSeparator && (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',' || c == '.' ||
                                  c == ';' || c == ':' || c == '!' || c == '?' || c == '"')) {
            pendingSpace = !out.empty();
            continue;
        }
        if (pendingSpace) {
            out += ' ';
            pendingSpace = false;
        }
        auto u = static_cast<unsigned char>(c);
        auto next = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0u;
        if (c >= 'A' && c <= 'Z') {
            out += static_cast<char>(c - 'A' + 'a');
        } else if (u == 0xC3 && next >= 0x80 && next <= 0x9E && next != 0x97) {
            // UTF-8 U+00C0..U+00DE (À..Þ, sauf ×) -> U+00E0..U+00FE
            out += c;
            out += static_cast<char>(next + 0x20);
            ++i;
        } else if (u == 0xC5 && next == 0x92) {   // Œ -> œ
            out += c;
            out += static_cast<char>(0x93);
            ++i;
        } else {
            out += c;
        }
    }
    return out;
}

std::vector<std::string> tokenize(const std::string& text) {
    std::vector<std::string> tokens;
    std::istringstream stream(normalize(text));
    std::string word;
    while (stream >> word) tokens.push_back(word);
    return tokens;
}

namespace {

bool matchesAt(const std::vector<std::string>& words, std::size_t pos, const std::vector<std::string>& form) {
    if (form.empty() || pos + form.size() > words.size()) return false;
    return std::equal(form.begin(), form.end(), words.begin() + static_cast<std::ptrdiff_t>(pos));
}

/// Description d'une valeur de position, pour les messages d'erreur.
std::string describe(const Slot& slot) {
    if (slot.isParam()) return slot.param().type().name();
    if (slot.isActors()) return "acteurs";
    return "terme";
}

} // namespace

// ---------------------------------------------------------------------------
// Arguments
// ---------------------------------------------------------------------------
const std::any& Arguments::at(std::size_t i) const {
    if (i >= values.size())
        throw std::out_of_range("Arguments : pas de valeur " + std::to_string(i) + " (il y en a " +
                                std::to_string(values.size()) + ")");
    return values[i];
}

namespace {
template <class T>
const T& typed(const std::any& v, std::size_t i, const char* what) {
    const T* p = std::any_cast<T>(&v);
    if (!p) throw std::logic_error("Arguments : la valeur " + std::to_string(i) + " n'est pas " + what);
    return *p;
}
} // namespace

long long Arguments::integer(std::size_t i) const { return typed<long long>(at(i), i, "un entier"); }

double Arguments::decimal(std::size_t i) const {
    const std::any& v = at(i);
    if (const long long* n = std::any_cast<long long>(&v)) return static_cast<double>(*n);
    return typed<double>(v, i, "un nombre");
}

bool Arguments::boolean(std::size_t i) const { return typed<bool>(at(i), i, "un booléen"); }
char Arguments::character(std::size_t i) const { return typed<char>(at(i), i, "un caractère"); }
const std::string& Arguments::word(std::size_t i) const { return typed<std::string>(at(i), i, "un mot"); }

std::chrono::milliseconds Arguments::duration(std::size_t i) const {
    return typed<std::chrono::milliseconds>(at(i), i, "une durée");
}

const Term& Arguments::term(std::size_t i) const { return *typed<const Term*>(at(i), i, "un terme"); }

const std::vector<const Actor*>& Arguments::actorsAt(std::size_t i) const {
    return typed<std::vector<const Actor*>>(at(i), i, "une liste d'acteurs");
}

// ---------------------------------------------------------------------------
// Term / Slot
// ---------------------------------------------------------------------------
Term::Term(std::vector<std::string> forms) {
    if (forms.empty()) throw std::invalid_argument("un terme a besoin d'au moins une forme");
    for (auto& f : forms) {
        auto words = tokenize(f);
        if (words.empty()) throw std::invalid_argument("forme vide dans un terme");
        forms_.push_back(normalize(f));
        tokens_.push_back(std::move(words));
    }
}

ActorParam actors(std::initializer_list<std::reference_wrapper<const ActorType>> types, Count count) {
    ActorParam p{{}, count};
    for (const ActorType& t : types) p.types.push_back(&t);
    return p;
}

Slot::Slot(std::initializer_list<std::reference_wrapper<const Term>> choices) {
    for (const Term& t : choices) choices_.push_back(&t);
    if (choices_.empty()) throw std::invalid_argument("position d'ordre sans terme");
}

std::type_index Slot::valueType() const {
    if (isParam()) return param().type().valueType();
    if (isActors()) return typeid(std::vector<const Actor*>);
    if (isChoice()) return typeid(const Term*);
    return typeid(void);
}

// ---------------------------------------------------------------------------
// Order
// ---------------------------------------------------------------------------
Order::Order(std::vector<Slot> slots, const ActorType* owner, ActorAction actorAction, GlobalAction globalAction)
    : slots_(std::move(slots)), owner_(owner),
      actorAction_(std::move(actorAction)), globalAction_(std::move(globalAction)) {
    if (slots_.empty()) throw std::invalid_argument("un ordre a besoin d'au moins un terme");
    if (owner_ ? !actorAction_ : !globalAction_) throw std::invalid_argument("ordre sans action");
    // Les noms sont cherchés avant les ordres, et un paramètre en tête ferait
    // reconnaître l'ordre à partir de n'importe quel nombre : un ordre commence
    // toujours par un terme.
    if (slots_.front().isActors() || slots_.front().isParam())
        throw std::invalid_argument("un ordre doit commencer par un terme (pas un paramètre ni des acteurs)");

    std::size_t actorSlots = 0;
    for (const Slot& slot : slots_) {
        if (!slot.isActors()) continue;
        const ActorParam& p = slot.actorParam();
        if (++actorSlots > 1) throw std::invalid_argument("un ordre a au plus une position acteurs");
        if (p.types.empty()) throw std::invalid_argument("position acteurs sans type consommable");
        if (p.count.min == 0 || p.count.max < p.count.min)
            throw std::invalid_argument("nombre d'acteurs invalide (min >= 1 et max >= min)");
    }
}

std::string Order::name() const {
    std::string out;
    for (const Slot& slot : slots_) {
        if (!out.empty()) out += ' ';
        if (slot.isParam()) {
            out += '<' + slot.param().type().name() + '>';
            if (slot.param().defaultValue()) out += '?';
            continue;
        }
        if (slot.isActors()) {
            const ActorParam& p = slot.actorParam();
            out += '<';
            for (std::size_t i = 0; i < p.types.size(); ++i) out += (i ? "|" : "") + p.types[i]->name();
            out += ' ' + std::to_string(p.count.min);
            if (p.count.max != p.count.min)
                out += ".." + (p.count.max == Count::unlimited ? std::string("*") : std::to_string(p.count.max));
            out += '>';
            continue;
        }
        if (!slot.isChoice()) {
            out += slot.choices().front()->name();
            continue;
        }
        out += '[';
        for (std::size_t i = 0; i < slot.choices().size(); ++i)
            out += (i ? "|" : "") + slot.choices()[i]->name();
        out += ']';
    }
    return out;
}

bool betterMatch(const Order::Match& a, const Order::Match& b) {
    if (a.end != b.end) return a.end > b.end;
    const bool aOk = a.status == Order::Match::Status::Ok, bOk = b.status == Order::Match::Status::Ok;
    if (aOk != bOk) return aOk;
    return a.homophones > b.homophones;   // « deux » lu « de » de préférence
}

std::optional<Order::Match> Order::match(const std::vector<std::string>& words, std::size_t pos,
                                         const MatchContext& context) const {
    std::optional<Match> best;
    Arguments args;
    search(words, pos, 0, context, args, 0, best);
    return best;
}

void Order::search(const std::vector<std::string>& words, std::size_t pos, std::size_t index,
                   const MatchContext& context, Arguments& args, int homophones, std::optional<Match>& best) const {
    // Mots de liaison tolérés entre deux positions (pas avant la première).
    if (index > 0 && index < slots_.size() && context.skipFillers) {
        const std::size_t after = context.skipFillers(words, pos);
        if (after != pos) searchAt(words, after, index, context, args, homophones, true, best);
    }
    searchAt(words, pos, index, context, args, homophones, false, best);
}

void Order::searchAt(const std::vector<std::string>& words, std::size_t pos, std::size_t index,
                     const MatchContext& context, Arguments& args, int homophones, bool afterFiller,
                     std::optional<Match>& best) const {
    using Status = Match::Status;
    auto consider = [&best, homophones](Match m, int extraHomophones = 0) {
        m.homophones = homophones + extraHomophones;
        if (!best || betterMatch(m, *best)) best = std::move(m);
    };
    if (index == slots_.size()) {
        consider(Match{pos, args, Status::Ok});
        return;
    }
    const Slot& slot = slots_[index];

    if (slot.isParam()) {
        const Param& param = slot.param();
        if (param.defaultValue()) {   // paramètre facultatif : essayer aussi sans lui
            args.values.push_back(*param.defaultValue());
            search(words, pos, index + 1, context, args, homophones, best);
            args.values.pop_back();
        }
        // Homophone d'un mot de liaison suivi d'une valeur (« deux cents » entendu
        // pour « de cent ») : lecture avec le mot de liaison, préférée à égalité
        // (betterMatch). Seulement si une valeur suit vraiment : « avance deux » = 2.
        if (context.skipHomophone && !afterFiller) {   // « de deux cents » : le « de » est déjà là
            const std::size_t after = context.skipHomophone(words, pos);
            auto h = after > pos ? param.type().read(words, after) : std::nullopt;
            if (h && h->end > after) {
                if (!h->valid) {
                    consider(Match{h->end, args, Status::InvalidParameter}, 1);
                } else {
                    args.values.push_back(std::move(h->value));
                    search(words, h->end, index + 1, context, args, homophones + 1, best);
                    args.values.pop_back();
                }
            }
        }
        auto v = param.type().read(words, pos);
        if (!v || v->end <= pos) {
            if (!param.defaultValue()) consider(Match{pos, args, Status::MissingParameter});
            return;
        }
        if (!v->valid) {
            consider(Match{v->end, args, Status::InvalidParameter});
            return;
        }
        args.values.push_back(std::move(v->value));
        search(words, v->end, index + 1, context, args, homophones, best);
        args.values.pop_back();
        return;
    }

    if (slot.isActors()) {
        auto named = context.readActors ? context.readActors(words, pos) : std::nullopt;
        if (!named) {
            consider(Match{pos, args, Status::MissingParameter});
            return;
        }
        std::vector<const Actor*> found = std::move(named->actors);
        const std::size_t end = named->end;
        const ActorParam& p = slot.actorParam();
        bool valid = p.count.accepts(found.size());
        for (const Actor* a : found)
            valid = valid && std::find(p.types.begin(), p.types.end(), &a->type()) != p.types.end();
        if (!valid) {
            Match m{end, args, Status::InvalidParameter};
            m.args.actors.insert(m.args.actors.end(), found.begin(), found.end());
            consider(std::move(m));
            return;
        }
        const std::size_t before = args.actors.size();
        args.actors.insert(args.actors.end(), found.begin(), found.end());
        args.values.push_back(found);
        search(words, end, index + 1, context, args, homophones, best);
        args.values.pop_back();
        args.actors.resize(before);
        return;
    }

    for (const Term* term : slot.choices()) {
        for (const auto& form : term->tokens()) {
            if (!matchesAt(words, pos, form)) continue;
            if (slot.isChoice()) {
                args.terms.push_back(term);
                args.values.push_back(term);
            }
            search(words, pos + form.size(), index + 1, context, args, homophones, best);
            if (slot.isChoice()) {
                args.terms.pop_back();
                args.values.pop_back();
            }
        }
    }
}

void Order::execute(const Actor& actor, const Arguments& args) const {
    if (actorAction_) actorAction_(actor, args);
}

void Order::execute(const Arguments& args) const {
    if (globalAction_) globalAction_(args);
}

// ---------------------------------------------------------------------------
// ActorType
// ---------------------------------------------------------------------------
Order& ActorType::order(std::vector<Slot> slots, ActorAction action) {
    orders_.push_back(std::make_unique<Order>(std::move(slots), this, std::move(action), GlobalAction{}));
    return *orders_.back();
}

Order& ActorType::order(std::vector<Slot> slots, const Method& method) {
    if (!method.takesArguments) {
        std::vector<const Slot*> valued;
        for (const Slot& s : slots)
            if (s.producesValue()) valued.push_back(&s);
        if (method.accepts.size() != valued.size())
            throw std::invalid_argument("vc::method : la méthode a " + std::to_string(method.accepts.size()) +
                                        " paramètre(s), l'ordre produit " + std::to_string(valued.size()) +
                                        " valeur(s)");
        for (std::size_t i = 0; i < valued.size(); ++i)
            if (!method.accepts[i](valued[i]->valueType()))
                throw std::invalid_argument("vc::method : le paramètre " + std::to_string(i + 1) +
                                            " de la méthode ne peut pas recevoir la valeur « " +
                                            describe(*valued[i]) + " »");
    }
    return order(std::move(slots), method.action);
}

std::vector<const Order*> ActorType::orders() const {
    std::vector<const Order*> out;
    for (const auto& o : orders_) out.push_back(o.get());
    return out;
}

// ---------------------------------------------------------------------------
// Vocabulary
// ---------------------------------------------------------------------------
Term& Vocabulary::term(std::vector<std::string> forms) {
    terms_.push_back(std::make_unique<Term>(std::move(forms)));
    return *terms_.back();
}

ActorType& Vocabulary::actorType(const Term& term) {
    types_.push_back(std::make_unique<ActorType>(term));
    return *types_.back();
}

Actor& Vocabulary::actor(ActorType& type, const Term& term) {
    actors_.push_back(std::make_unique<Actor>(type, term));
    type.actors_.push_back(actors_.back().get());
    return *actors_.back();
}

Order& Vocabulary::order(std::vector<Slot> slots, GlobalAction action) {
    orders_.push_back(std::make_unique<Order>(std::move(slots), nullptr, ActorAction{}, std::move(action)));
    return *orders_.back();
}

void Vocabulary::fillers(const std::vector<std::string>& words) {
    for (const auto& w : words) {
        auto t = tokenize(w);
        if (t.empty()) throw std::invalid_argument("mot de liaison vide");
        fillerForms_.push_back(normalize(w));
        fillerTokens_.push_back(std::move(t));
    }
}

void Vocabulary::homophone(const std::string& heard, const std::string& filler) {
    if (std::find(fillerForms_.begin(), fillerForms_.end(), normalize(filler)) == fillerForms_.end())
        throw std::invalid_argument("homophone : « " + filler + " » n'est pas un mot de liaison déclaré (fillers)");
    auto t = tokenize(heard);
    if (t.empty()) throw std::invalid_argument("homophone vide");
    homophoneTokens_.push_back(std::move(t));
}

std::size_t Vocabulary::skipHomophone(const std::vector<std::string>& words, std::size_t pos) const {
    std::size_t end = pos;
    for (const auto& h : homophoneTokens_)
        if (matchesAt(words, pos, h)) end = std::max(end, pos + h.size());
    return end;
}

std::size_t Vocabulary::skipFillers(const std::vector<std::string>& words, std::size_t pos) const {
    for (;;) {
        std::size_t next = pos;
        for (const auto& f : fillerTokens_)
            if (matchesAt(words, pos, f)) next = std::max(next, pos + f.size());
        if (next == pos) return pos;
        pos = next;
    }
}

std::vector<const ActorType*> Vocabulary::types() const {
    std::vector<const ActorType*> out;
    for (const auto& t : types_) out.push_back(t.get());
    return out;
}

std::vector<const Actor*> Vocabulary::actors() const {
    std::vector<const Actor*> out;
    for (const auto& a : actors_) out.push_back(a.get());
    return out;
}

std::vector<const Order*> Vocabulary::globalOrders() const {
    std::vector<const Order*> out;
    for (const auto& o : orders_) out.push_back(o.get());
    return out;
}

const Actor* Vocabulary::findActor(const std::string& name) const {
    return const_cast<Vocabulary*>(this)->findActor(name);
}

Actor* Vocabulary::findActor(const std::string& name) {
    const std::string wanted = normalize(name);
    for (const auto& a : actors_)
        if (a->name() == wanted) return a.get();
    return nullptr;
}

std::vector<std::string> Vocabulary::phrases() const {
    std::set<std::string> unique;
    auto add = [&unique](const Term& t) { unique.insert(t.forms().begin(), t.forms().end()); };
    for (const auto& t : terms_) add(*t);
    for (const auto& t : types_) add(t->term());     // au cas où le terme vient d'ailleurs
    for (const auto& a : actors_) add(a->term());
    unique.insert(fillerForms_.begin(), fillerForms_.end());
    // Mots des paramètres (nombres, unités, listes de mots...)
    auto addParams = [&unique](const Order& o) {
        for (const Slot& s : o.slots())
            if (s.isParam())
                for (const auto& p : s.param().type().phrases()) unique.insert(normalize(p));
    };
    for (const auto& t : types_)
        for (const Order* o : t->orders()) addParams(*o);
    for (const auto& o : orders_) addParams(*o);
    return {unique.begin(), unique.end()};
}

} // namespace vc
