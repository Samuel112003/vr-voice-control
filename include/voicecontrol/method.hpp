#pragma once

// vc::method : relie un ordre à une méthode de l'objet de l'application.
//
//   struct Drone {
//       void avancer(int cases);
//       void tourner(const vc::Term& sens, double degres);
//       void tirerSur(const vc::Actor& cible);
//   };
//   drone.order({avance, vc::integer(1, 10).orDefault(1)},                 vc::method(&Drone::avancer));
//   drone.order({tourne, {gauche, droite}, vc::decimal(0, 360)},           vc::method(&Drone::tourner));
//   drone.order({tire, vc::actors({drone})},                               vc::method(&Drone::tirerSur));
//
// Les paramètres de la méthode reçoivent, dans l'ordre, les valeurs de l'ordre
// (Arguments::values). La correspondance (nombre et types) est vérifiée à la
// déclaration de l'ordre : une erreur lève std::invalid_argument tout de suite,
// pas au premier appel.
//
// Types de paramètres acceptés, selon la valeur :
//   entier (vc::integer, vc::ordinal)  : tout type entier (int, long...), ou flottant
//   décimal (vc::decimal)              : float, double
//   vc::boolean                        : bool        vc::character : char
//   vc::oneOf(mots)                    : std::string (valeur ou const&)
//   vc::duration                       : std::chrono::milliseconds, seconds... (converti)
//   position à choix                   : const vc::Term&
//   position acteurs                   : const vc::Actor& (méthode appelée une fois par
//                                        acteur consommé) ou const std::vector<const vc::Actor*>&
//   type sur mesure T                  : T ou const T&
// Une méthode qui prend un seul `const vc::Arguments&` reçoit tout, sans vérification.
//
// L'action ne fait rien si l'acteur n'est relié (setData) à aucun objet de type T.

#include "voicecontrol/vocabulary.hpp"

#include <array>
#include <chrono>
#include <type_traits>
#include <typeindex>
#include <utility>
#include <vector>

namespace vc {

/// Action liée à une méthode, avec de quoi vérifier ses paramètres (voir vc::method).
struct Method {
    ActorAction action;
    /// Un test par paramètre de la méthode : accepte-t-il une valeur de ce type ?
    std::vector<bool (*)(std::type_index)> accepts;
    /// Méthode qui prend `const Arguments&` : pas de vérification.
    bool takesArguments = false;

    operator ActorAction() const { return action; }
};

namespace detail {

template <class P>
using Bare = std::remove_cv_t<std::remove_reference_t<P>>;

template <class P>
constexpr bool isActorParam = std::is_same_v<Bare<P>, Actor>;

template <class P>
bool accepts(std::type_index slot) {
    using B = Bare<P>;
    if constexpr (std::is_same_v<B, Actor>) return slot == typeid(std::vector<const Actor*>);
    else if constexpr (std::is_same_v<B, Term>) return slot == typeid(const Term*);
    else if constexpr (std::is_same_v<B, bool>) return slot == typeid(bool);
    else if constexpr (std::is_same_v<B, char>) return slot == typeid(char);
    else if constexpr (std::is_integral_v<B>) return slot == typeid(long long);
    else if constexpr (std::is_floating_point_v<B>) return slot == typeid(double) || slot == typeid(long long);
    else if constexpr (isDuration<B>::value) return slot == typeid(std::chrono::milliseconds);
    else return slot == typeid(B);
}

/// Valeur `v` convertie pour le paramètre P (hors acteur, traité à part).
template <class P>
decltype(auto) extract(const std::any& v) {
    using B = Bare<P>;
    if constexpr (std::is_same_v<B, Term>) {
        return static_cast<const Term&>(*std::any_cast<const Term*>(v));
    } else if constexpr (std::is_same_v<B, bool> || std::is_same_v<B, char>) {
        return std::any_cast<B>(v);
    } else if constexpr (std::is_integral_v<B>) {
        return static_cast<B>(std::any_cast<long long>(v));
    } else if constexpr (std::is_floating_point_v<B>) {
        if (v.type() == typeid(long long)) return static_cast<B>(std::any_cast<long long>(v));
        return static_cast<B>(std::any_cast<double>(v));
    } else if constexpr (isDuration<B>::value) {
        return std::chrono::duration_cast<B>(std::any_cast<std::chrono::milliseconds>(v));
    } else {
        return static_cast<const B&>(*std::any_cast<B>(&v));
    }
}

template <class... P>
constexpr std::size_t actorParamIndex() {
    constexpr std::array<bool, sizeof...(P) + 1> flags = {isActorParam<P>..., false};
    for (std::size_t i = 0; i < sizeof...(P); ++i)
        if (flags[i]) return i;
    return sizeof...(P);
}

template <class P, std::size_t I>
decltype(auto) argument(const Arguments& args, const Actor* consumed) {
    if constexpr (isActorParam<P>) return static_cast<const Actor&>(*consumed);
    else return extract<P>(args.values[I]);
}

template <class T, class... P, std::size_t... I>
void invoke(T* object, void (T::*fn)(P...), const Arguments& args, std::index_sequence<I...>) {
    constexpr std::size_t actorIndex = actorParamIndex<P...>();
    if constexpr (actorIndex == sizeof...(P)) {
        (object->*fn)(argument<P, I>(args, nullptr)...);
    } else {
        // Un paramètre const Actor& : un appel par acteur consommé.
        for (const Actor* a : std::any_cast<const std::vector<const Actor*>&>(args.values[actorIndex]))
            (object->*fn)(argument<P, I>(args, a)...);
    }
}

} // namespace detail

/// Méthode qui reçoit tous les arguments, sans vérification.
template <class T>
Method method(void (T::*fn)(const Arguments&)) {
    Method m;
    m.takesArguments = true;
    m.action = [fn](const Actor& actor, const Arguments& args) {
        if (T* object = actor.data<T>()) (object->*fn)(args);
    };
    return m;
}

/// Méthode dont les paramètres reçoivent les valeurs de l'ordre, dans l'ordre.
template <class T, class... P>
Method method(void (T::*fn)(P...)) {
    static_assert(((detail::isActorParam<P> ? 1 : 0) + ... + 0) <= 1,
                  "vc::method : au plus un paramètre const vc::Actor&");
    Method m;
    m.accepts = {&detail::accepts<P>...};
    m.action = [fn](const Actor& actor, const Arguments& args) {
        if (T* object = actor.data<T>()) detail::invoke(object, fn, args, std::index_sequence_for<P...>{});
    };
    return m;
}

} // namespace vc
