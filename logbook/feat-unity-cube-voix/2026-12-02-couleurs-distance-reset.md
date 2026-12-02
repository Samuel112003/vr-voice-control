# Actions Unity : couleur, distance fixe, retour à la position de départ

## Ce qui a changé

Uniquement côté Unity (`unity/Runtime`), aucune modification de l'API C ni de la bibliothèque.

- **Identifiant d'action avec paramètre** : `nom:argument` (ex. `back:2`, `color:red`). `VoiceControllable.Execute` découpe au premier `:` ; l'argument est lu par l'action.
- **Distance** : `forward`, `back`, `left`, `right` acceptent une distance en mètres (`back:2`) ; sans argument, `step` (1 m par défaut). Lecture avec `CultureInfo.InvariantCulture` (le `.` décimal marche sur un Windows français).
- **Couleur** : `color:red`, `color:blue`, `color:green` changent `material.color` du premier `Renderer` de l'objet (ou d'un enfant).
- **Reset** : `reset` remet la position, la rotation et le matériau d'origine (`sharedMaterial` mémorisé dans `Awake`), et arrête le mouvement et la vitesse du Rigidbody.
- **Vocabulaire déclaré dans `VoiceSystem.cs`** (type `object`) :
  - `back:2` : « recule de deux mètres », « recule de 2 mètres », « recule de deux », « recule de 2 » ;
  - `color:red|blue|green` : « en rouge », « deviens rouge », « rouge » (et bleu/bleue, vert/verte) ;
  - `reset` : « reviens », « reviens à ta place », « à ta place », « réinitialise », « reset ».

## Pour la doc (à la réconciliation)

- `05-build-et-integration.md`, partie Unity : liste des actions de `VoiceControllable` et format `nom:argument`.
- `07-roadmap.md` : « recule de 2 » est figé dans le vocabulaire en attendant les paramètres numériques de la bibliothèque ; à remplacer par un vrai nombre (`vc_event.value` / `has_value` déjà réservés).

## Décision

- **Paramètre encodé dans l'identifiant d'action** plutôt qu'une nouvelle fonction de l'API C : aucune modification de l'API ni de la bibliothèque, chaque variante est un ordre distinct. La bibliothèque choisit la correspondance la plus longue, donc « recule de deux mètres » l'emporte sur « recule ». Provisoire pour la distance.

## Non évident

- Vosk écrit les nombres en lettres (« deux ») ; le clavier en chiffres (« 2 ») : les deux formes sont déclarées.
- Les couleurs sont accessibles à tous les objets du type `object` (« cube rouge » marche aussi).
- Un objet tenu par une manette VR est replacé dans la main par le template : le lâcher avant « reviens ».
- Le système d'affordance du template VR (survol/sélection) peut modifier temporairement la couleur affichée.
- Vérifié côté C (texte → événement) : « cube recule de deux mètres » → `cube/back:2`, « sphère rouge » → `sphere/color:red`, « la sphère en bleu » → `sphere/color:blue`.
