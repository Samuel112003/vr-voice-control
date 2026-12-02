#pragma once

#include "voicecontrol/parameters.hpp"

#include <any>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <typeindex>
#include <vector>

namespace vc {

class Actor;
class ActorType;
class Term;
struct Method;

/// Paramètres passés à l'action d'un ordre.
///
/// `values` contient, **dans l'ordre de la phrase**, une valeur par position
/// qui en produit une : position à choix (le terme choisi), paramètre
/// (nombre, mot, durée...), position acteurs (la liste des acteurs).
/// Les positions à un seul terme (« avance ») n'en produisent pas.
///
///   {tourne, {gauche, droite}, de, vc::integer()}  ->  term(0), integer(1)
class Arguments {
public:
    std::vector<std::any> values;
    std::vector<const Term*> terms;     // raccourci : termes choisis, dans l'ordre
    std::vector<const Actor*> actors;   // raccourci : acteurs consommés

    std::size_t size() const { return values.size(); }

    // Accès typés à la i-ème valeur. Lèvent std::out_of_range (indice) ou
    // std::logic_error (la valeur n'est pas de ce type).
    long long integer(std::size_t i) const;
    double decimal(std::size_t i) const;   // accepte aussi un entier
    bool boolean(std::size_t i) const;
    char character(std::size_t i) const;
    const std::string& word(std::size_t i) const;
    std::chrono::milliseconds duration(std::size_t i) const;
    const Term& term(std::size_t i) const;
    const std::vector<const Actor*>& actorsAt(std::size_t i) const;

    /// Valeur d'un type sur mesure (vc::oneOf<T>, vc::custom<T>...).
    template <class T>
    const T& get(std::size_t i) const {
        const T* v = std::any_cast<T>(&at(i));
        if (!v) throw std::logic_error("Arguments : la valeur " + std::to_string(i) + " n'est pas du type demandé");
        return *v;
    }

private:
    const std::any& at(std::size_t i) const;
};

/// Action d'un ordre de type d'acteur : reçoit l'acteur qui exécute.
using ActorAction = std::function<void(const Actor&, const Arguments&)>;

/// Action d'un ordre global (adressé à l'application elle-même).
using GlobalAction = std::function<void(const Arguments&)>;

/// Mot ou groupe de mots reconnaissable.
/// La première forme donne son nom au terme ; les suivantes sont des variantes
/// (pluriel, conjugaison, nombre en lettres...) qui désignent le même terme.
class Term {
public:
    /// Lève std::invalid_argument si `forms` est vide ou contient une forme vide.
    explicit Term(std::vector<std::string> forms);

    const std::string& name() const { return forms_.front(); }
    const std::vector<std::string>& forms() const { return forms_; }
    /// Chaque forme découpée en mots.
    const std::vector<std::vector<std::string>>& tokens() const { return tokens_; }

private:
    std::vector<std::string> forms_;
    std::vector<std::vector<std::string>> tokens_;
};

/// Nombre d'acteurs consommés par une position acteurs : intervalle {min, max}.
struct Count {
    static constexpr std::size_t unlimited = std::numeric_limits<std::size_t>::max();
    std::size_t min;
    std::size_t max;
    bool accepts(std::size_t n) const { return n >= min && n <= max; }
};

inline Count exactly(std::size_t n) { return {n, n}; }
inline Count atLeast(std::size_t n) { return {n, Count::unlimited}; }
inline Count atMost(std::size_t n) { return {1, n}; }
inline Count between(std::size_t min, std::size_t max) { return {min, max}; }

/// Position acteurs : types consommables et nombre d'acteurs.
struct ActorParam {
    std::vector<const ActorType*> types;
    Count count;
};

/// Déclare une position acteurs dans un ordre :
///   drone.order({tire, vc::actors({drone, char}, vc::atLeast(1))}, ...);
ActorParam actors(std::initializer_list<std::reference_wrapper<const ActorType>> types,
                  Count count = atLeast(1));

/// Position d'un ordre : un terme imposé, un choix entre plusieurs termes,
/// un paramètre, ou des acteurs consommés.
///   {tourne, {gauche, droite}}               -> "tourne" puis "gauche" ou "droite"
///   {avance, vc::integer(1, 10)}             -> "avance" puis un entier
///   {tire, vc::actors({drone}, exactly(1))}  -> "tire" puis un drone
class Slot {
public:
    Slot(const Term& term) : choices_{&term} {}
    Slot(std::initializer_list<std::reference_wrapper<const Term>> choices);
    Slot(ActorParam actors) : actors_(std::move(actors)) {}
    Slot(Param param) : param_(std::move(param)) {}

    const std::vector<const Term*>& choices() const { return choices_; }
    /// Vrai si plusieurs termes sont possibles : le terme choisi est passé à l'action.
    bool isChoice() const { return choices_.size() > 1; }
    bool isActors() const { return actors_.has_value(); }
    const ActorParam& actorParam() const { return *actors_; }
    bool isParam() const { return param_.has_value(); }
    const Param& param() const { return *param_; }
    /// Vrai si la position produit une valeur dans Arguments::values.
    bool producesValue() const { return isChoice() || isActors() || isParam(); }
    /// Type de cette valeur (const Term*, std::vector<const Actor*>, ou celui du paramètre).
    std::type_index valueType() const;

private:
    std::vector<const Term*> choices_;
    std::optional<ActorParam> actors_;
    std::optional<Param> param_;
};

/// Acteurs désignés à une position du texte (noms d'acteurs ou de types consécutifs).
struct NamedActors {
    std::vector<const Actor*> actors;
    std::size_t end;   // position du mot qui suit les noms
};

/// Lit les acteurs consommés par une position acteurs à partir de words[pos]
/// (aucun : nullopt). Fourni par l'analyseur, qui sait distinguer une cible
/// d'un nom qui est le sujet de l'ordre suivant.
using ActorReader = std::function<std::optional<NamedActors>(const std::vector<std::string>& words, std::size_t pos)>;

/// Ce dont un ordre a besoin, en plus des mots, pour se reconnaître.
struct MatchContext {
    ActorReader readActors;   // lit une liste d'acteurs
    /// Position après les mots de liaison (« et », « sur »...) qui commencent à pos.
    std::function<std::size_t(const std::vector<std::string>& words, std::size_t pos)> skipFillers;
    /// Position après un homophone de mot de liaison à pos (« deux » pour « de »), ou pos.
    std::function<std::size_t(const std::vector<std::string>& words, std::size_t pos)> skipHomophone;
};

/// Suite de positions associée à une action.
class Order {
public:
    struct Match {
        enum class Status {
            Ok,
            MissingParameter,   // paramètre ou acteurs absents (sans valeur par défaut)
            InvalidParameter,   // valeur refusée : hors bornes, type d'acteur non consommable, nombre d'acteurs...
            MissingActors = MissingParameter,   // anciens noms
            InvalidActors = InvalidParameter,
        };
        std::size_t end;   // position du mot qui suit ce qui a été reconnu
        Arguments args;
        Status status = Status::Ok;
        /// Homophones lus comme mots de liaison (« deux » lu « de ») : à égalité,
        /// la lecture qui en utilise le plus l'emporte.
        int homophones = 0;
    };

    /// Lève std::invalid_argument : aucune position, action vide, première position
    /// qui n'est pas un terme, plus d'une position acteurs, position acteurs sans
    /// type, ou nombre d'acteurs invalide.
    Order(std::vector<Slot> slots, const ActorType* owner, ActorAction actorAction, GlobalAction globalAction);

    const std::vector<Slot>& slots() const { return slots_; }
    /// Type d'acteur qui connaît l'ordre, ou nullptr pour un ordre global.
    const ActorType* owner() const { return owner_; }
    /// Description lisible, ex : "tourne à [gauche|droite]", "avance <entier 1..10>?".
    std::string name() const;

    /// Correspondance commençant à words[pos], si elle existe : la plus longue,
    /// à longueur égale une correspondance Ok plutôt qu'en erreur, puis celle qui
    /// lit le plus d'homophones comme mots de liaison (voir Vocabulary::homophone).
    std::optional<Match> match(const std::vector<std::string>& words, std::size_t pos,
                               const MatchContext& context = {}) const;

    void execute(const Actor& actor, const Arguments& args) const;
    void execute(const Arguments& args) const;

private:
    void search(const std::vector<std::string>& words, std::size_t pos, std::size_t index,
                const MatchContext& context, Arguments& args, int homophones, std::optional<Match>& best) const;
    void searchAt(const std::vector<std::string>& words, std::size_t pos, std::size_t index,
                  const MatchContext& context, Arguments& args, int homophones, bool afterFiller,
                  std::optional<Match>& best) const;

    std::vector<Slot> slots_;
    const ActorType* owner_;
    ActorAction actorAction_;
    GlobalAction globalAction_;
};

/// Vrai si `a` est préférable à `b` : plus long ; à longueur égale, Ok ; puis
/// davantage d'homophones lus comme mots de liaison.
bool betterMatch(const Order::Match& a, const Order::Match& b);

/// Modèle d'acteur : définit les ordres que ses acteurs savent exécuter.
/// Prononcer le terme du type désigne tous ses acteurs à la fois.
class ActorType {
public:
    explicit ActorType(const Term& term) : term_(&term) {}

    /// Déclare un ordre (voir Order pour les erreurs possibles).
    Order& order(std::vector<Slot> slots, ActorAction action);

    /// Déclare un ordre dont l'action est une méthode (vc::method). Vérifie dès
    /// la déclaration que les paramètres de la méthode correspondent aux valeurs
    /// de l'ordre (nombre et types) ; lève std::invalid_argument sinon.
    Order& order(std::vector<Slot> slots, const Method& method);

    const Term& term() const { return *term_; }
    const std::string& name() const { return term_->name(); }
    std::vector<const Order*> orders() const;
    const std::vector<const Actor*>& actors() const { return actors_; }

    /// Exception au réglage global VoiceController::setImplicitSingleActor()
    /// pour ce type : true = son acteur, s'il est seul de son type, reçoit ses
    /// ordres sans être nommé ; false = il doit toujours être nommé.
    void setImplicitSingleActor(bool enabled) { implicit_ = enabled; }
    /// Retire l'exception : le réglage global s'applique de nouveau.
    void clearImplicitSingleActor() { implicit_.reset(); }
    /// Exception propre à ce type, ou nullopt (réglage global).
    std::optional<bool> implicitSingleActor() const { return implicit_; }

private:
    friend class Vocabulary;
    std::optional<bool> implicit_;
    const Term* term_;
    std::vector<std::unique_ptr<Order>> orders_;
    std::vector<const Actor*> actors_;
};

/// Élément de l'application que l'on peut appeler par son terme (ex : "drone 1").
///
/// Un acteur peut être relié à l'objet de l'application qu'il représente,
/// pour que les actions (partagées par tout le type) agissent dessus :
///
///   vocab.actor(drone, vocab.term({"drone 1", "drone un"})).setData(&monDrone1);
///   drone.order({avance}, [](const vc::Actor& a, const vc::Arguments&) { a.data<Drone>()->avancer(); });
class Actor {
public:
    Actor(const ActorType& type, const Term& term) : type_(&type), term_(&term) {}

    const ActorType& type() const { return *type_; }
    const Term& term() const { return *term_; }
    const std::string& name() const { return term_->name(); }

    /// Relie l'acteur à un objet de l'application (non possédé : il doit
    /// rester valide tant que l'acteur existe).
    template <class T>
    Actor& setData(T* object) {
        data_ = object;
        return *this;
    }

    /// Objet relié par setData, ou nullptr si aucun objet ou si T ne
    /// correspond pas exactement au type passé à setData.
    template <class T>
    T* data() const {
        auto p = std::any_cast<T*>(&data_);
        return p ? *p : nullptr;
    }

private:
    const ActorType* type_;
    const Term* term_;
    std::any data_;
};

/// Registre des termes, des types d'acteurs, des acteurs, des ordres globaux
/// et des mots de liaison. Les références retournées restent valides tant que
/// le Vocabulary existe.
class Vocabulary {
public:
    /// Déclare un terme. Lève std::invalid_argument si aucune forme.
    Term& term(std::vector<std::string> forms);

    /// Déclare un type d'acteur désigné par `term` (ex : "drones").
    ActorType& actorType(const Term& term);

    /// Déclare un acteur de type `type`, appelé par `term`.
    Actor& actor(ActorType& type, const Term& term);

    /// Déclare un ordre global : adressé à l'application, sans acteur exécutant.
    Order& order(std::vector<Slot> slots, GlobalAction action);

    /// Déclare des mots de liaison (« et », « sur », « de »...) : tolérés entre
    /// les positions d'un ordre et entre les acteurs d'une liste, sans effet.
    /// « drone un tire sur drone deux et sur drone trois ». Peut être appelé
    /// plusieurs fois (les mots s'ajoutent). Aucun mot n'est prédéfini.
    void fillers(const std::vector<std::string>& words);

    /// Position après les mots de liaison qui commencent à words[pos].
    std::size_t skipFillers(const std::vector<std::string>& words, std::size_t pos) const;

    /// Déclare que le moteur peut écrire `heard` à la place du mot de liaison
    /// `filler` (homophones : Vosk écrit souvent « deux » pour « de »).
    /// Devant un paramètre, `heard` suivi d'une valeur est alors lu **de
    /// préférence** comme le mot de liaison, si les deux lectures sont aussi
    /// complètes et valides : « tourne deux cents degrés » = « tourne de cent
    /// degrés » ; « avance deux » reste 2 (aucune valeur ne suit).
    /// Lève std::invalid_argument si `filler` n'est pas un mot de liaison déclaré.
    void homophone(const std::string& heard, const std::string& filler);

    /// Position après un homophone de mot de liaison à words[pos], ou pos.
    std::size_t skipHomophone(const std::vector<std::string>& words, std::size_t pos) const;

    std::vector<const ActorType*> types() const;
    std::vector<const Actor*> actors() const;
    std::vector<const Order*> globalOrders() const;

    /// Acteur dont le nom (première forme) est `name`, ou nullptr.
    const Actor* findActor(const std::string& name) const;
    Actor* findActor(const std::string& name);

    /// Toutes les formes connues (expressions, triées, sans doublon), mots des
    /// paramètres et mots de liaison compris : ce que le moteur de
    /// reconnaissance doit savoir reconnaître.
    std::vector<std::string> phrases() const;

private:
    std::vector<std::unique_ptr<Term>> terms_;
    std::vector<std::unique_ptr<ActorType>> types_;
    std::vector<std::unique_ptr<Actor>> actors_;
    std::vector<std::unique_ptr<Order>> orders_;
    std::vector<std::string> fillerForms_;
    std::vector<std::vector<std::string>> fillerTokens_;
    std::vector<std::vector<std::string>> homophoneTokens_;
};

/// Normalise un texte : minuscules (y compris lettres accentuées latines),
/// ponctuation (, . ; : ! ? ") remplacée par des espaces (sauf le séparateur
/// décimal entre deux chiffres : « 2,5 »), espaces réduits.
std::string normalize(const std::string& text);

/// Découpe un texte en mots normalisés.
std::vector<std::string> tokenize(const std::string& text);

} // namespace vc

#include "voicecontrol/method.hpp"
