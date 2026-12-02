# Compléments : règles, API, démo et pièges non encore notés

Complète les entrées précédentes de la branche (`2026-11-25-deselection-et-delai-de-selection`, `2026-11-25-parametres-des-ordres`, `2026-12-02-homophones-des-mots-de-liaison`, `2026-12-02-acteur-seul-de-son-type-desactive-par-defaut`), qui restent justes. Chaque règle ci-dessous a été vérifiée dans le code et à l'exécution (démo au clavier) le 02/12.

## 1. Règles d'analyse non encore notées

1. **Mots de liaison hors d'un ordre** : ignorés comme les mots inconnus, et ils **n'interrompent pas** une suite de noms. « drone un et drone deux avancez » vise les deux drones.
2. **Mots de liaison et règle du sujet** : le dernier nom d'une liste d'acteurs consommés devient sujet de l'ordre suivant même s'il en est séparé par des mots de liaison. « drone un tire sur drone deux et drone trois avance » : drone 1 tire sur drone 2, puis drone 3 avance (et devient la cible).
3. **Où les mots de liaison sont tolérés dans un ordre** : avant toute position sauf la première, et entre les acteurs d'une liste. Après la dernière position, ils ne font pas partie de l'ordre : ils sont ensuite ignorés comme mots hors ordre (« avance de trois cases » : « cases » n'est pas consommé, sans conséquence).
4. **Ordre dont seul le début correspond : ignoré sans signalement.** Si le premier terme est reconnu mais pas la suite (terme imposé absent), rien n'est exécuté et `onUnhandled` n'est **pas** appelé. Exemple démo : l'ordre est `{va, x, nombre, y, nombre}` ; « drone un va en trois cinq » (sans « x » / « y ») ne fait rien, en silence. Le signalement ne couvre que les ordres reconnus en entier mais non exécutables (paramètre manquant ou invalide, pas de destinataire, ambigu). Limite connue, voir § 5.
5. **Homophones** : appliqués **seulement devant un paramètre** (pas devant un terme, ni dans une liste d'acteurs).
6. **Paramètre avec valeur par défaut** : les deux lectures sont essayées (valeur prononcée, valeur par défaut) ; la plus longue l'emporte.
7. **Ordre de préférence complet entre deux correspondances** : la plus longue ; puis valide plutôt que refusée ; puis celle qui lit le plus d'homophones comme mots de liaison ; puis l'ordre déclaré en premier.
8. **Paramètre caractère** : « a », « e », « i », « o », « u », « y », « elle »… sont aussi des mots courants. Ils ne sont lus comme lettres qu'à la position d'un paramètre `vc::character()`, mais il faut en tenir compte en choisissant les mots d'un ordre.

À reporter dans **`02-concepts.md`** : § Règles d'analyse (règles 1, 4, 7), § Mots de liaison (2, 3, 5 ; section à créer, voir entrée du 25/11), § Paramètres (6, 8).

## 2. Données de langue dans la bibliothèque : préciser la convention

La lecture des nombres (« quatre-vingt-dix-sept », « virgule », « moins »), des ordinaux, des lettres (« bé », « double vé ») et les unités de durée (« secondes », « et demie ») sont **en français, dans la bibliothèque**. Ce n'est pas du vocabulaire métier (aucun acteur, ordre ou mot d'application n'est prédéfini), mais ce sont des données de langue.

- **`CLAUDE.md` § Conventions** (à modifier sur `dev`, comme la doc) : préciser que « aucun vocabulaire métier » n'interdit pas les données de **langue** nécessaires aux types de paramètres, et que les mots propres à un projet (mots de liaison, homophones, mots de booléen, listes) restent déclarés par l'application.
- **`07-roadmap.md` § Questions ouvertes** : rendre ces données configurables le jour où une autre langue sera nécessaire.

## 3. API : détails non notés

- `Slot` : nouveau constructeur `Slot(Param)`, et `isParam()`, `param()`, `producesValue()` (la position produit une valeur dans `Arguments::values`), `valueType()` (type de cette valeur : `const Term*`, `std::vector<const Actor*>` ou celui du paramètre).
- `Arguments` était une structure à deux champs ; c'est maintenant une **classe** (`values`, `terms`, `actors`, accès typés). Le code qui la construisait par accolades (`Arguments{termes, acteurs}`) ne compile plus.
- `vc::ParamValue::valid` : `false` = valeur reconnue mais refusée (l'ordre est refusé avec `InvalidParameter`, au lieu d'être ignoré).
- Organisation des en-têtes : `vocabulary.hpp` inclut `parameters.hpp` (au début) et `method.hpp` (à la fin) ; `voicecontrol.hpp` inclut les deux ; `src/parameters.cpp` est ajouté à la bibliothèque dans `CMakeLists.txt`.

À reporter dans **`03-architecture.md`** (tableau des modules, organisation des en-têtes) et **`04-api.md`** (`Slot`, `Arguments`).

## 4. Démo : ce qui a changé et ce qu'il faut savoir pour l'utiliser

Aucune de ces informations n'est dans la doc (seule la liste de phrases en tête de `examples/drone_demo/main.cpp` est à jour).

- **4 drones** (« drone un » à « drone quatre »), une caméra, un char (cible sans ordre).
- **Touches** (puis Entrée ; au clavier, préfixées par `/`) : `p` pause, `v` veille, `r` reprise, `i` bascule « acteur seul de son type sans le nommer » (désactivé au démarrage).
- **Mots déclarés par la démo** : veille « pause » / « mets en pause », réveil « reprends » / « reprise » / « reprends l'écoute », désélection « repos », mots de liaison (de, en, et, sur, case(s), mètre(s), degré(s), fois), homophone « deux » → « de ».
- **Phrases** : « avance de trois cases » (défaut 1), « tourne à gauche de quarante-cinq degrés » (défaut 90), « va en **x** deux **y** moins trois virgule cinq » (« x » et « y » obligatoires), « couleur verte », « tire sur drone deux et sur drone trois deux fois », « caméra zoom » (la caméra doit être nommée).
- **`Drone::say()` n'est pas un ordre vocal** : c'est la fonction d'affichage de la démo, utilisée par les autres méthodes. Pour faire parler un acteur, il faut déclarer un ordre (ex : « dis » + `vc::oneOf({"bonjour", …})`).

À reporter dans **`05-build-et-integration.md`** (section sur la démo : touches et phrases) et éventuellement le `README.md` racine.

## 5. Questions ouvertes à ajouter à `07-roadmap.md`

- **Signaler un ordre commencé mais incomplet** (§ 1.4) : nouveau motif `onUnhandled` (« forme non reconnue ») quand le premier terme d'un ordre est reconnu mais pas la suite.
- **Homophones ailleurs que devant un paramètre** (dans les listes d'acteurs, devant un terme) : pas de besoin constaté pour l'instant.
- **Langues** : données de langue configurables (§ 2).

## 6. Pièges de développement (à ajouter à `05-build-et-integration.md` et à `CLAUDE.md` sur `dev`)

- **Démo ouverte pendant une compilation** : Windows refuse de remplacer `drone_demo.exe` (« Permission denied »), `cmake --build` s'arrête **avant** de reconstruire les tests, et `ctest` relance alors l'**ancien** `test_parser.exe` : « tous les tests passent » peut être faux. Fermer la démo avant de compiler, ou compiler les tests seuls (`cmake --build build --target test_parser`) et vérifier la date de l'exécutable. Constaté deux fois sur cette branche.
- **Lecteur réseau `H:`** : les exécutables mettent plusieurs secondes à démarrer (déjà noté dans l'entrée sur la désélection) ; en compter la marge pour tout test chronométré.
