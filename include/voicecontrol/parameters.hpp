#pragma once

// Paramètres d'un ordre : nombres, caractères, mots d'une liste, durées...
// (« avance de deux », « va en x trois y cinq », « couleur rouge »).
//
// Un paramètre est une position d'un ordre qui produit une valeur, transmise à
// l'action dans Arguments. Les types fournis lisent le français (nombres en
// lettres, tels que Vosk les écrit, ou en chiffres). Chaque projet peut ajouter
// ses propres types (vc::custom, vc::oneOf<T>, ou une classe ParamType).

#include <any>
#include <chrono>
#include <climits>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeindex>
#include <utility>
#include <vector>

namespace vc {

std::vector<std::string> tokenize(const std::string& text);

/// Valeur lue par un type de paramètre.
struct ParamValue {
    std::any value;
    std::size_t end;     // position du mot qui suit la valeur
    bool valid = true;   // false : valeur reconnue mais refusée (hors bornes) : l'ordre est refusé
};

/// Type de paramètre. Pour un type sur mesure, dériver de cette classe, ou
/// plus simplement utiliser vc::custom() ou vc::oneOf<T>().
class ParamType {
public:
    virtual ~ParamType() = default;

    /// Nom lisible, pour les messages et Order::name() (ex : "entier 1..100").
    virtual std::string name() const = 0;

    /// Type C++ de la valeur produite (ex : typeid(long long)).
    virtual std::type_index valueType() const = 0;

    /// Lit une valeur à partir de words[pos] (mots normalisés). nullopt si
    /// rien ne correspond.
    virtual std::optional<ParamValue> read(const std::vector<std::string>& words, std::size_t pos) const = 0;

    /// Expressions à ajouter à la grammaire du moteur (pour que Vosk les entende).
    virtual std::vector<std::string> phrases() const { return {}; }
};

/// Position paramètre d'un ordre.
class Param {
public:
    explicit Param(std::shared_ptr<const ParamType> type);

    /// Valeur utilisée si le paramètre n'est pas prononcé (« avance » = « avance de 1 »).
    /// Lève std::invalid_argument si la valeur n'est pas du type du paramètre.
    template <class T>
    Param orDefault(T value) const;

    const ParamType& type() const { return *type_; }
    const std::optional<std::any>& defaultValue() const { return default_; }

private:
    std::shared_ptr<const ParamType> type_;
    std::optional<std::any> default_;
};

// --- Types fournis -----------------------------------------------------------

/// Entier (valeur : long long). « deux », « vingt et un », « moins trois », « 42 ».
Param integer(long long min = LLONG_MIN, long long max = LLONG_MAX);

/// Décimal (valeur : double). Accepte aussi les entiers. « trois virgule cinq », « 2,5 ».
Param decimal(double min = -std::numeric_limits<double>::infinity(),
              double max = std::numeric_limits<double>::infinity());

/// Lettre a-z (valeur : char, en minuscule). « b », « bé », « double vé ».
Param character();

/// Un mot parmi une liste (valeur : std::string, le mot reconnu tel que déclaré).
/// Un mot peut faire plusieurs mots (« bleu ciel »).
Param oneOf(std::vector<std::string> words);

/// Un mot parmi une liste, chaque entrée donnant une valeur de type T
/// (énumération, structure...). Une entrée peut avoir plusieurs formes :
///   vc::oneOf<Couleur>({{{"rouge"}, Couleur::Rouge}, {{"vert", "verte"}, Couleur::Vert}})
template <class T>
Param oneOf(std::vector<std::pair<std::vector<std::string>, T>> entries);

/// Booléen (valeur : bool) : formes vraies et fausses choisies par le projet.
///   vc::boolean({"oui", "allumé"}, {"non", "éteint"})
Param boolean(std::vector<std::string> trueForms, std::vector<std::string> falseForms);

/// Durée (valeur : std::chrono::milliseconds) : un nombre suivi d'une unité
/// (millisecondes, secondes, minutes, heures), « et demie » accepté.
/// « trois secondes », « une minute et demie », « 2,5 secondes ».
Param duration();

/// Ordinal (valeur : long long). « premier », « deuxième », « vingt et unième », « 3e ».
Param ordinal(long long min = 1, long long max = LLONG_MAX);

/// Type sur mesure à partir d'une fonction de lecture : elle reçoit les mots
/// et la position, et renvoie la valeur et la position qui la suit (ou nullopt).
template <class T>
Param custom(std::string name,
             std::function<std::optional<std::pair<T, std::size_t>>(const std::vector<std::string>&, std::size_t)> read,
             std::vector<std::string> phrases = {});

// --- Outils pour écrire ses propres types ------------------------------------

/// Nombre lu à words[pos] : valeur, entier ou non, position qui suit.
struct NumberRead {
    double value;
    bool isInteger;
    std::size_t end;
};

/// Lit un nombre français à words[pos] (en lettres ou en chiffres, « moins »,
/// « virgule »). Les nombres collés ne fusionnent pas : « trois cinq » donne 3.
std::optional<NumberRead> readNumber(const std::vector<std::string>& words, std::size_t pos);

/// Mots des nombres, à ajouter à la grammaire d'un type qui lit des nombres.
std::vector<std::string> numberPhrases();

// =============================================================================
// Implémentation des modèles
// =============================================================================

namespace detail {

template <class T>
struct isDuration : std::false_type {};
template <class R, class P>
struct isDuration<std::chrono::duration<R, P>> : std::true_type {};

/// Formes tokenisées d'une liste, et la plus longue qui correspond à words[pos].
std::vector<std::vector<std::vector<std::string>>> tokenizeForms(const std::vector<std::vector<std::string>>& forms);
std::optional<std::pair<std::size_t, std::size_t>> longestForm(
    const std::vector<std::vector<std::vector<std::string>>>& forms, const std::vector<std::string>& words,
    std::size_t pos);   // (indice de l'entrée, fin)

template <class T>
class OneOfType : public ParamType {
public:
    explicit OneOfType(std::vector<std::pair<std::vector<std::string>, T>> entries, std::string name = {})
        : name_(std::move(name)) {
        std::vector<std::vector<std::string>> forms;
        for (auto& [f, v] : entries) {
            if (f.empty()) throw std::invalid_argument("vc::oneOf : entrée sans forme");
            forms.push_back(f);
            values_.push_back(std::move(v));
            for (const auto& s : f) phrases_.push_back(s);
        }
        if (forms.empty()) throw std::invalid_argument("vc::oneOf : liste vide");
        tokens_ = tokenizeForms(forms);
    }
    std::string name() const override {
        return name_.empty() ? "un de " + std::to_string(values_.size()) : name_;
    }
    std::type_index valueType() const override { return typeid(T); }
    std::optional<ParamValue> read(const std::vector<std::string>& words, std::size_t pos) const override {
        auto m = longestForm(tokens_, words, pos);
        if (!m) return std::nullopt;
        return ParamValue{values_[m->first], m->second, true};
    }
    std::vector<std::string> phrases() const override { return phrases_; }

private:
    std::string name_;
    std::vector<T> values_;
    std::vector<std::vector<std::vector<std::string>>> tokens_;
    std::vector<std::string> phrases_;
};

template <class T>
class CustomType : public ParamType {
public:
    using Reader = std::function<std::optional<std::pair<T, std::size_t>>(const std::vector<std::string>&, std::size_t)>;
    CustomType(std::string name, Reader read, std::vector<std::string> phrases)
        : name_(std::move(name)), read_(std::move(read)), phrases_(std::move(phrases)) {
        if (!read_) throw std::invalid_argument("vc::custom : fonction de lecture vide");
    }
    std::string name() const override { return name_; }
    std::type_index valueType() const override { return typeid(T); }
    std::optional<ParamValue> read(const std::vector<std::string>& words, std::size_t pos) const override {
        auto r = read_(words, pos);
        if (!r || r->second <= pos) return std::nullopt;
        return ParamValue{std::move(r->first), r->second, true};
    }
    std::vector<std::string> phrases() const override { return phrases_; }

private:
    std::string name_;
    Reader read_;
    std::vector<std::string> phrases_;
};

} // namespace detail

template <class T>
Param Param::orDefault(T value) const {
    Param p = *this;
    const std::type_index want = type_->valueType();
    if constexpr (std::is_arithmetic_v<T> && !std::is_same_v<T, bool> && !std::is_same_v<T, char>) {
        if (want == typeid(long long)) p.default_ = static_cast<long long>(value);
        else if (want == typeid(double)) p.default_ = static_cast<double>(value);
        else p.default_ = value;
    } else if constexpr (detail::isDuration<T>::value) {
        p.default_ = std::chrono::duration_cast<std::chrono::milliseconds>(value);
    } else if constexpr (std::is_convertible_v<T, std::string> && !std::is_same_v<T, std::string>) {
        p.default_ = std::string(value);
    } else {
        p.default_ = std::move(value);
    }
    if (std::type_index(p.default_->type()) != want)
        throw std::invalid_argument("orDefault : valeur d'un autre type que le paramètre (" + type_->name() + ")");
    return p;
}

template <class T>
Param oneOf(std::vector<std::pair<std::vector<std::string>, T>> entries) {
    return Param(std::make_shared<detail::OneOfType<T>>(std::move(entries)));
}

template <class T>
Param custom(std::string name,
             std::function<std::optional<std::pair<T, std::size_t>>(const std::vector<std::string>&, std::size_t)> read,
             std::vector<std::string> phrases) {
    return Param(std::make_shared<detail::CustomType<T>>(std::move(name), std::move(read), std::move(phrases)));
}

} // namespace vc
