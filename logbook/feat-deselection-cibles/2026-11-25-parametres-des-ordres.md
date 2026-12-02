# Paramètres des ordres : nombres, mots, durées, types sur mesure ; mots de liaison ; vc::method typé

## Ce qui a changé

### Paramètres
Nouvelle position d'ordre : le **paramètre** (`include/voicecontrol/parameters.hpp`). Il lit une valeur dans la phrase et la transmet à l'action. Les acteurs consommés (`vc::actors`) et les positions à choix (`{gauche, droite}`) restent disponibles et produisent aussi une valeur.

| Fabrique | Valeur | Exemples prononcés |
|---|---|---|
| `vc::integer(min, max)` | `long long` | « deux », « vingt et un », « quatre-vingt-dix-sept », « moins trois », « 42 » |
| `vc::decimal(min, max)` | `double` (accepte les entiers) | « trois virgule cinq », « un virgule zéro cinq », « 2,5 » |
| `vc::character()` | `char` | « b », « bé », « double vé », « i grec » |
| `vc::oneOf({"rouge", "vert", "bleu ciel"})` | `std::string` | un mot (ou une expression) de la liste |
| `vc::oneOf<T>({{{"vert", "verte"}, Couleur::Vert}, …})` | `T` | chaque entrée de la liste donne une valeur de l'application (énumération…) |
| `vc::boolean({"oui", "allumé"}, {"non", "éteint"})` | `bool` | formes choisies par le projet (aucune par défaut) |
| `vc::duration()` | `std::chrono::milliseconds` | « trois secondes », « une minute et demie », « 2,5 secondes » |
| `vc::ordinal(min, max)` | `long long` | « premier », « deuxième », « vingt et unième », « 3e » |
| `vc::custom<T>(nom, lecture, mots)` | `T` | type sur mesure : fonction de lecture fournie par le projet |

- **Valeur par défaut** : `vc::integer(1, 10).orDefault(1)` : « avance » seul vaut « avance de 1 ». Vérifiée au type du paramètre (`std::invalid_argument` sinon).
- **Bornes** : une valeur hors bornes (ou un décimal pour un entier) est reconnue mais **refusée** : l'ordre n'est pas exécuté, `onUnhandled` reçoit `InvalidParameter`.
- **Paramètre absent** (sans défaut) : `MissingParameter`. En fin de phrase, l'ordre est mis en attente comme pour les acteurs : « drone un monte… *(pause)* … de trois ».
- **Coordonnées** : pas de type dédié, elles se composent : `{va, x, vc::decimal(), y, vc::decimal()}`.
- **Pas de texte libre** (décidé avec l'utilisateur) : la grammaire restreinte de Vosk ne retranscrit que les mots déclarés ; un « texte » est un mot d'une liste (`vc::oneOf`).
- Pour écrire ses propres types : dériver de `vc::ParamType` (lecture, type de valeur, mots pour la grammaire), ou `vc::custom<T>`. Outils publics : `vc::readNumber(mots, pos)` (lecture d'un nombre français, littérale) et `vc::numberPhrases()`.
- Les mots des paramètres (nombres, unités de durée, mots des listes, lettres…) sont ajoutés automatiquement à la grammaire (`Vocabulary::phrases()`).

### Arguments reçus par l'action
`vc::Arguments` devient une classe : `values` contient **une valeur par position qui en produit une, dans l'ordre de la phrase** (choix, paramètre, liste d'acteurs ; les termes fixes n'en produisent pas). Accès typés : `integer(i)`, `decimal(i)`, `boolean(i)`, `character(i)`, `word(i)`, `duration(i)`, `term(i)`, `actorsAt(i)`, `get<T>(i)` ; `std::logic_error` si le type ne correspond pas, `std::out_of_range` si l'indice n'existe pas. `terms` et `actors` restent comme raccourcis.

### Mots de liaison
`vocab.fillers({"de", "en", "et", "sur", "cases", "degrés", "fois"})` : mots tolérés **entre les positions d'un ordre** et **entre les acteurs d'une liste**, sans effet : « drone un tire sur drone deux et sur drone trois », « avance de trois cases ». Aucun mot prédéfini (règle : pas de vocabulaire dans la bibliothèque). Ils font partie de la grammaire. Pas avant la première position d'un ordre. Les mots inconnus ne sont **pas** tolérés à l'intérieur d'un ordre (seulement ceux déclarés), pour qu'un ordre ne se forme pas à travers du bruit.

### vc::method typé
`vc::method(&Drone::avancer)` relie les paramètres de la méthode, dans l'ordre, aux valeurs de l'ordre : `void avancer(int)`, `void tourner(const vc::Term&, double)`, `void aller(double, double)`, `void attendre(std::chrono::seconds)` (converti), `void peindre(Couleur)` (valeur de `oneOf<Couleur>`), `void tirerSur(const vc::Actor&, int)` (un appel par acteur consommé). **La correspondance (nombre et types) est vérifiée à la déclaration de l'ordre** : `ActorType::order(slots, const vc::Method&)` lève `std::invalid_argument` avec un message précis. Une méthode `void f(const vc::Arguments&)` reçoit tout sans vérification. L'ancienne surcharge `f(const vc::Term&)` « premier terme choisi quel que soit le nombre de valeurs » disparaît : le nombre de paramètres doit maintenant correspondre.

### Autres changements
- `Order::Match::Status` et `Rejection::Reason` : `MissingActors` / `InvalidActors` deviennent `MissingParameter` / `InvalidParameter` (les anciens noms restent comme alias).
- Un ordre doit **commencer par un terme** (ni paramètre ni acteurs) : sinon il serait reconnu à partir de n'importe quel nombre.
- **Ordre en attente** généralisé : complété si, recollé au début de la phrase suivante, il se reconnaît au-delà de ses propres mots (avant : seulement si la phrase commençait par des noms).
- `normalize()` conserve le séparateur décimal entre deux chiffres (« 2,5 », « 2.5 »).
- `Order::match()` prend un `vc::MatchContext` (lecture des acteurs + mots de liaison) au lieu d'un `ActorReader`.
- Démo : avance de N cases (défaut 1), tourne de N degrés (défaut 90), va en x / y, couleur (`oneOf<Couleur>`), tire N fois ; mots de liaison déclarés.
- Tests : `testNumbers`, `testParameters`, `testTypedMethods` dans `tests/test_parser.cpp`.

## Doc à mettre à jour

- **`02-concepts.md`** : § « Types d'acteurs, acteurs, ordres » : un ordre est une suite de positions — terme, choix, **paramètre**, acteurs consommés ; un ordre commence toujours par un terme. Nouvelle section « Paramètres » (tableau des types ci-dessus, valeur par défaut, bornes → refus, coordonnées composées, pas de texte libre et pourquoi). Nouvelle section « Mots de liaison ». § Ordres qui consomment des acteurs, règle 8 et § Ordre coupé par une pause : généraliser à « paramètre manquant » (`MissingParameter`) et à la nouvelle règle de complétion de l'ordre en attente. § Règles d'analyse, règle 1 (normalisation) : séparateur décimal conservé.
- **`04-api.md`** : § 2 : remplacer `args.terms[0]` par `args.term(0)` et présenter `Arguments` (values + accès typés) ; remplacer le tableau `vc::method` par les règles de correspondance typée et la vérification à la déclaration ; nouvelle section « Paramètres » avec un exemple par type, `orDefault`, `vc::custom` / `ParamType` / `vc::readNumber` ; nouvelle section « Mots de liaison » ; § Ordres non exécutés : tableau des raisons avec `MissingParameter` / `InvalidParameter` (alias des anciens noms).
- **`03-architecture.md`** : tableau des modules : ajouter `parameters.hpp` (types de paramètres, lecture des nombres français) et `method.hpp` (`vc::method` typé) ; `vocabulary.hpp` : `Slot` peut être un paramètre, `Arguments`, `MatchContext`, mots de liaison.
- **`07-roadmap.md`** : retirer la question ouverte « Paramètres numériques » (résolue) ; ajouter dans « Fait ». Nouvelle question ouverte possible : plusieurs positions acteurs par ordre (toujours limité à une).
- **`08-glossaire.md`** : ajouter « Paramètre », « Valeur par défaut », « Mot de liaison », « Type de paramètre sur mesure » ; « Position » inclut le paramètre ; « Arguments » : values + accès typés.

## Décision (numéro à attribuer)

**Paramètres typés, mots de liaison, vc::method typé**
- **Contexte** : les ordres ne pouvaient prendre en paramètre que des acteurs (et des termes à choix) ; il fallait des nombres, des mots, des coordonnées… et tolérer les petits mots qu'un utilisateur dit naturellement.
- **Choix** :
  - un paramètre est une position typée (`ParamType`) qui lit une valeur et fournit ses mots à la grammaire ; types fournis : entier, décimal, caractère, mot d'une liste (texte ou valeur sur mesure), booléen, durée, ordinal ; types sur mesure possibles ;
  - les valeurs arrivent dans l'ordre de la phrase (`Arguments::values`), avec des accès typés ;
  - les mots de liaison sont déclarés par le projet, tolérés entre les positions et entre les acteurs d'une liste ;
  - `vc::method` relie les paramètres d'une méthode aux valeurs, vérifié à la déclaration.
- **Écartés** :
  - le texte libre (dictée) : impossible avec la grammaire restreinte de Vosk sans un second moteur, et pas nécessaire (décidé avec l'utilisateur) ;
  - un type « coordonnées » dédié : les coordonnées se composent avec des décimaux ;
  - ignorer tout mot inconnu à l'intérieur d'un ordre : un ordre pourrait se former à travers du bruit ; seuls les mots de liaison déclarés sont tolérés ;
  - des mots de liaison ou de booléen prédéfinis : la bibliothèque ne contient pas de vocabulaire.

## À savoir (constaté en test vocal)

- **Vosk entend « de » comme « deux »** : « avance de trois cases » arrive en « avance deux trois cases ». Contourné dans `vc::integer`, `vc::decimal` et `vc::duration` : « deux » immédiatement suivi d'un autre nombre est lu comme « de » (« deux trois » ne peut pas être un seul nombre). `vc::readNumber` reste littéral, pour les types sur mesure qui lisent plusieurs nombres d'affilée. À mentionner dans la doc (§ Paramètres) : c'est un comportement voulu.
- Vosk écrit les nombres composés avec des traits d'union (« quarante-cinq », « dix-sept ») : ils sont lus correctement, et ces formes sont dans la grammaire.
