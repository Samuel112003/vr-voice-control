# Acteur seul de son type sans le nommer : désactivé par défaut, réglable globalement et par type

## Ce qui a changé

- **Problème** : la règle « l'acteur seul de son type reçoit ses ordres sans être nommé » est contre-intuitive quand cet acteur partage des ordres avec d'autres types. Dans la démo, drones et caméra savent tous « avancer » : quand le drone visé est désélectionné (désélection manuelle ou délai de 10 s), « avance » fait partir la caméra, que l'utilisateur avait oubliée.
- **Nouveau comportement** :
  - la règle est **désactivée par défaut** : l'acteur seul de son type doit être nommé, comme les autres ;
  - réglage global, modifiable à tout moment (et depuis n'importe quel thread) : `ctrl.setImplicitSingleActor(true/false)`, `ctrl.implicitSingleActor()` (aussi sur `CommandParser`) ;
  - **exception par type**, prioritaire sur le réglage global : `cameraType.setImplicitSingleActor(true)` (la caméra peut être pilotée sans la nommer, même si la règle est désactivée globalement) ou `false` (elle doit toujours être nommée, même si la règle est activée) ; `clearImplicitSingleActor()` retire l'exception ; `implicitSingleActor()` renvoie l'exception ou `nullopt` ;
  - `CommandParser::isImplicit(type)` : le type n'a qu'un acteur, et son exception (ou à défaut le réglage global) l'autorise ;
  - **les ordres globaux ne sont pas concernés** : ils restent toujours actifs (« urgence », « repos », « pause »…).
- Conséquence sur un comportement validé auparavant : « drone un, zoom » (le drone ne sait pas zoomer) faisait zoomer la caméra par repli ; règle désactivée, l'ordre est refusé (`NoRecipient`) et drone 1 reste visé.
- Résolution des destinataires (`CommandParser::matchOrder`) : étape 2 (repli) = ordres globaux + acteurs des types pour lesquels `isImplicit` est vrai ; étape 3 (`NoRecipient`) = tous les autres types.
- Tests : `testImplicitSingleActor()` (défaut, cas de la désélection, ordres globaux, exception par type dans les deux sens, retrait de l'exception, bascule à chaud). La scène de test commune active la règle (`Scene(true)` par défaut), car la plupart des tests existants portent sur le repli.
- Démo : la caméra doit être nommée (« caméra zoom ») ; touche `i` (`/i` au clavier) pour basculer la règle globale ; commentaire montrant `cameraType.setImplicitSingleActor(true)`.

## Doc à mettre à jour

- **`02-concepts.md` § Règles d'analyse, règle 5.2** : le repli comprend toujours les **ordres globaux** ; l'acteur seul de son type n'en fait partie que si la règle est activée (désactivée par défaut, réglable globalement et par type). Réécrire l'exemple « Avec une seule caméra, « zoom » suffit ; « drone un, zoom » fait zoomer la caméra » en conséquence (vrai seulement si la règle est activée pour la caméra), et ajouter le cas motivant (désélection puis « avance »). Règles 5.3 et 6 : préciser « si la règle est activée ». § Ordres qui consomment des acteurs, règle 6 : inchangée (renvoie aux règles habituelles).
- **`04-api.md`** : nouvelle sous-section (près de la sélection, § 5) : `ctrl.setImplicitSingleActor()`, `type.setImplicitSingleActor()` / `clearImplicitSingleActor()`, ordres globaux toujours actifs ; tableau des raisons : `NoRecipient` et `Ambiguous` mentionnent « acteurs uniques » : ajouter « si la règle est activée ».
- **`08-glossaire.md`** : « Repli » : ordre global, ou acteur seul de son type si la règle est activée pour ce type.
- **Décisions** : la décision **D7** dit que l'acteur seul de son type est un repli ; elle n'est pas remplacée mais précisée. Créer une nouvelle décision (ci-dessous) et, dans `06-decisions.md`, garder D7 « en vigueur » en ajoutant « précisée par Dn » (ou l'équivalent retenu à la réconciliation).
- **`07-roadmap.md`** : ajouter dans « Fait ».

## Décision (numéro à attribuer)

**Acteur seul de son type : à nommer par défaut**
- **Contexte** : le repli vers l'acteur seul de son type (D7) fait exécuter un ordre par un acteur non nommé ; quand cet acteur partage l'ordre avec d'autres types et que la cible vient d'être désélectionnée (désélection, délai de sélection), il part sans que l'utilisateur l'ait voulu.
- **Choix** : règle désactivée par défaut ; réglage global modifiable à tout moment ; exception par type, prioritaire, dans les deux sens. Les ordres globaux restent toujours actifs (ils ne désignent pas un acteur).
- **Écartés** :
  - règle toujours active (comportement d'avant) : effet surprenant décrit ci-dessus ;
  - repli automatique seulement si aucun autre type ne connaît l'ordre : règle sans réglage, mais moins prévisible (ajouter un ordre à un type changerait le comportement d'un autre type sans y toucher) ;
  - réglage global seul : on perdait le confort d'une caméra unique pilotée sans la nommer.
- **Principe** : par défaut, la bibliothèque ne fait rien d'inattendu ; le confort se choisit explicitement.
