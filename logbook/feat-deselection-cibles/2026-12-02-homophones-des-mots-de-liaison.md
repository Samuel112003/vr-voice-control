# Homophones des mots de liaison (« deux » entendu pour « de »)

**Remplace** le paragraphe « À savoir » de l'entrée `2026-11-25-parametres-des-ordres.md` sur la confusion « de » / « deux » : la règle codée en dur décrite là-bas (« deux » suivi d'un nombre qui ne s'y combine pas) a été retirée.

## Ce qui a changé

- **Problème** : Vosk écrit souvent « deux » pour le mot de liaison « de ». « tourne à gauche de cent degrés » arrive en « tourne à gauche deux cents degrés », lu 200 au lieu de 100. La première correction ne couvrait que « deux » suivi d'un nombre qui ne s'y combine pas (« deux trois ») ; « deux cents » forme bien un nombre, donc elle ne s'appliquait pas.
- **Règle** (demandée par l'utilisateur) : quand il est probable que l'utilisateur ait dit un mot facultatif, cette lecture l'emporte en cas de conflit.
  - Le projet déclare la confusion : `vocab.homophone("deux", "de")` (`de` doit être un mot de liaison déjà déclaré, sinon `std::invalid_argument`). Rien n'est codé en dur dans la bibliothèque (règle : pas de vocabulaire dans la bibliothèque) ; d'autres paires peuvent être déclarées.
  - Devant un **paramètre**, l'homophone peut être lu comme le mot de liaison ; si les deux lectures sont **aussi longues et aussi valides**, celle avec le mot de liaison gagne (`betterMatch` : longueur, puis Ok, puis nombre d'homophones lus comme mots de liaison — nouveau champ `Order::Match::homophones`).
  - Seulement si une **valeur suit** : « avance deux » = 2, « avance deux cases » = 2.
  - Pas si le **vrai mot de liaison vient d'être dit** : « de deux cents » = 200 (Vosk : « deux deux cents » = 200 aussi, le premier « deux » étant lu « de »).
  - Une lecture invalide ne l'emporte jamais sur une valide : avec `vc::integer(150, 250)`, « deux cents » = 200 (100 serait hors bornes).
  - `vc::readNumber` reste littéral (types sur mesure qui lisent plusieurs nombres).
- Ajouts d'API : `Vocabulary::homophone()`, `Vocabulary::skipHomophone()`, `MatchContext::skipHomophone`.
- Démo : `v.homophone("deux", "de")`. Tests dans `testParameters` (avec et sans déclaration, « deux cents », « de deux cents », « deux deux cents », « avance deux », « deux virgule cinq », bornes). Vérifié à la voix (synthèse vocale + Vosk) : 100°, 200°, 3 cases, 2 cases.

## Doc à mettre à jour

- **`02-concepts.md`**, section « Mots de liaison » (à créer, voir l'entrée du 25/11) : ajouter un paragraphe « Homophones » avec la règle ci-dessus et les exemples (« deux cents degrés » → 100 ; « de deux cents » → 200 ; « avance deux » → 2). § Règles d'analyse : l'ordre de préférence entre correspondances devient « la plus longue, puis valide, puis celle qui lit un homophone comme mot de liaison ».
- **`04-api.md`**, section « Mots de liaison » : `vocab.homophone("deux", "de")`, à déclarer après `fillers()`.
- **`05-build-et-integration.md`** ou § Vosk : signaler la confusion « de » / « deux » du petit modèle français et la déclaration recommandée.
- **`08-glossaire.md`** : « Homophone (de mot de liaison) ».

## Décision (numéro à attribuer, ou à fusionner avec celle de l'entrée du 25/11)

- **Contexte** : confusion acoustique « de » / « deux » du moteur, qui fausse les nombres (« deux cents » au lieu de « de cent »).
- **Choix** : homophones déclarés par le projet ; devant un paramètre, à égalité de longueur et de validité, la lecture « mot de liaison » est préférée, car un mot facultatif comme « de » est plus probable qu'un nombre collé à un autre.
- **Écartés** : règle codée en dur pour « deux » (vocabulaire dans la bibliothèque, et ne couvrait pas « deux cents ») ; préférence systématique pour le nombre (donnait 200 pour « de cent »).
- **Conséquence** : pour dire 200, il faut le « de » (« tourne de deux cents degrés ») ; dit sans « de », « deux cents » est compris comme « de cent ».
