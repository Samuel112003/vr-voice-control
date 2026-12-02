# Micro dans Unity (Vosk via l'API C)

## Ce qui a changé

**API C (`bindings/c`)**
- `vc_has_speech()` : 1 si la DLL est compilée avec Vosk (`VC_WITH_VOSK=ON`), 0 sinon.
- `vc_load_speech_model(ctrl, model_path, sample_rate)` : crée un `VoskRecognizer` et le branche avec `setRecognizer`, qui transmet à Vosk la grammaire du vocabulaire **déjà déclaré**. Renvoie -1 si le modèle est introuvable ou si la DLL est sans Vosk.
- `vc_feed_audio(ctrl, samples, count)` : échantillons PCM 16 bits mono ; renvoie le nombre d'ordres reconnus, mis dans la même file que `vc_handle_text` (lue par `vc_poll`).
- `vc_last_transcript(ctrl)` : phrase reconnue pendant le dernier `vc_feed_audio` (chaîne vide sinon), obtenue via `onTranscript`.
- `bindings/c/CMakeLists.txt` : `vc_copy_vosk_runtime(test_c_api)` pour que le test trouve `libvosk.dll` sous Windows.
- `test_c_api` : appels invalides, audio sans modèle, modèle absent, affichage de `vc_has_speech`.

**Unity (`unity/Runtime`)**
- `VoiceControlNative.cs` : déclarations P/Invoke des fonctions ci-dessus (`short[]` pour l'audio, `IntPtr` + UTF-8 pour le texte) ; `SetDllDirectory(Assets/Plugins/x86_64)` (Windows uniquement) pour que Windows trouve `libvosk.dll` et son runtime MinGW.
- `VoiceSystem.cs` : champs `useMicrophone`, `microphoneDevice` (vide = micro par défaut), `modelFolder` (dans `StreamingAssets`). Capture avec `Microphone` de Unity (16 kHz, tampon circulaire de 2 s), envoi des nouveaux échantillons à chaque `Update`, conversion float → 16 bits. Affiche l'état du micro (`Listening: …` / `Microphone off: …`) et la phrase entendue (`Heard "…" -> n order(s)`).

## Pour la doc (à la réconciliation)

- `04-api.md`, section API C : ajouter les 4 fonctions et l'ordre d'appel (déclarer le vocabulaire, **puis** charger le modèle).
- `05-build-et-integration.md`, intégration Unity avec Vosk :
  - DLL dans `Assets/Plugins/x86_64` (Editor + Standalone, x86_64) : `voicecontrol_c.dll`, `libvosk.dll`, `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll` ;
  - modèle dans `Assets/StreamingAssets/vosk-model-small-fr-0.22/` ;
  - Visual Studio : cocher `VC_WITH_VOSK` dans les paramètres CMake, puis « Supprimer le cache et reconfigurer » si `VOSK_DLL-NOTFOUND` reste en cache.
- `07-roadmap.md` : « plugin Unity avec micro » fait (PC, Unity Editor).

## Décision

- **Capture audio par Unity (`Microphone`) plutôt que par `vc::Microphone` (winmm).** Le micro se choisit dans Unity, et la même approche fonctionnera sur Quest autonome (Android), où winmm n'existe pas. La reconnaissance tourne sur le thread principal (appel depuis `Update`) : simple, sans synchronisation ; à déplacer sur un thread si le coût devient visible.

## Non évident

- La phrase n'est disponible qu'après un silence (fin de phrase détectée par Vosk) : rien ne s'affiche pendant qu'on parle.
- La grammaire restreint Vosk aux mots déclarés ; le reste devient `[unk]` et est ignoré. Afficher les mots en direct demanderait d'exposer le résultat partiel de Vosk (`vosk_recognizer_partial_result`) dans `ISpeechRecognizer` / `VoskRecognizer`.
- Après modification d'un script, Unity peut garder l'ancienne version du composant : le retirer puis le remettre sur l'objet.
- Le débogueur Visual Studio affiche « Exception levée » pour les exceptions rattrapées par les `try/catch` de l'API C (tests « empty forms » et « missing model ») : c'est attendu, le programme se termine avec le code 0.
- Testé : `test_c_api` sous Windows (MSVC, Vosk 0.3.45) ; dans Unity, le micro démarre (`Listening`).
