# Pilotage d'objets Unity à la voix (texte) via l'API C

Branche partie de `jade/unity-integration` (API C : `vc_handle_text`, `vc_event`, `vc_poll`).

## Ce qui a changé

**API C (`bindings/c`)**
- Déclaration du vocabulaire depuis le C : `vc_add_actor_type(ctrl, type, forms)`, `vc_add_actor(ctrl, type, forms)`, `vc_add_order(ctrl, type, action, forms)`. Les variantes prononcées sont séparées par `|` (`"avance|avancez"`), la première forme est le nom principal. Retour 0 / -1.
- Chaque ordre déclaré par `vc_add_order` reçoit une action générique qui dépose un `vc_event` (acteur, id d'action, cible, choix) dans la file lue par `vc_poll`. La bibliothèque n'exécute rien côté moteur.
- `vc_clear_targets(ctrl)` : expose `VoiceController::clearTargets()`.
- `vc_handle_text` renvoie le nombre d'ordres reconnus (mis en file).
- `test_c_api` : chemin complet texte → événement (« cube avance » → `cube / forward`, repli sur l'acteur unique, formes de plusieurs mots, deuxième acteur).

**Unity (`unity/Runtime`)**
- `VoiceControlNative.cs` : P/Invoke de toutes les fonctions, chaînes passées en `byte[]` UTF-8 (pas de marshaling ANSI), lecture des `const char*` du `vc_event` en UTF-8.
- `VoiceControllable.cs` : `id` (nom principal prononcé) + `otherNames` ; actions `forward`, `back`, `left`, `right` (relatives à la vue de `Camera.main`, à plat) et `jump`. Déplacement par vitesse du Rigidbody s'il est dynamique, `MovePosition` s'il est cinématique, sinon `transform`.
- `VoiceSystem.cs` (remplace `Samples/NativeCoreTest.cs`) : crée le contrôleur, déclare le type `object` et ses ordres, enregistre chaque `VoiceControllable` comme acteur, lit la file dans `Update()` (thread principal). Champ texte IMGUI dans le Game view pour taper une phrase en Play.

## Pour la doc (à la réconciliation)

- `04-api.md` : nouvelle section « API C » : liste des fonctions ci-dessus, format `forms` avec `|`, durée de vie des chaînes de `vc_poll` (jusqu'au prochain appel ou `vc_destroy`), un événement par acteur.
- `07-roadmap.md` : « couche C pour Unity » et « plugin Unity » passent en fait (texte uniquement) ; reste : micro/Vosk via l'API C, chargement JSON du vocabulaire, paramètres numériques (`value`/`has_value` déjà réservés dans `vc_event`).

## Décision

- **Exécution des ordres par file plutôt que par callback vers le C#.** Le moteur relève les ordres dans sa boucle (`Update`, `Tick`). Raisons : la bibliothèque ne connaît pas les objets du moteur ; l'écoute micro tournera sur un autre thread alors que Unity n'autorise les modifications d'objets que sur le thread principal ; les callbacks natif → C# sont fragiles (ramasse-miettes, IL2CPP sur Quest). Alternative écartée : callback C enregistré depuis C#.

## Non évident

- Le vocabulaire Unity (type `object`, ordres) est déclaré dans `VoiceSystem.cs`, côté application, conformément à la règle « pas de vocabulaire métier dans la bibliothèque ». Il sera remplacé par le chargement JSON.
- Les formes accentuées doivent figurer telles quelles (`sphère`) : la normalisation met en minuscules mais ne retire pas les accents.
- Testé : `ctest` 2/2 (Linux, GCC). Les scripts C# n'ont pas encore été compilés dans Unity.
