// Démo : pilotage de drones et d'une caméra à la voix ou au clavier.
//
//   drone_demo.exe                    micro (si compilé avec Vosk), sinon clavier
//   drone_demo.exe --texte            clavier : chaque ligne simule une phrase entendue
//   drone_demo.exe --wav phrase.wav   fichier WAV PCM 16 bits mono (Vosk)
//   drone_demo.exe --model <dossier>  autre modèle Vosk
//
// Phrases à essayer :
//   « drone un avance »                 un acteur
//   « drone un drone deux décollez »    plusieurs acteurs
//   « les drones atterrissez »          tous les acteurs d'un type
//   « drone deux » puis « tourne à gauche »   la cible reste visée d'une phrase à l'autre
//   « drone un caméra avancez »         chaque cible dont le type connaît l'ordre
//   « caméra zoom »                     la caméra doit être nommée, même seule de son type (touche i : bascule)
//   « urgence », « coucou »             ordres globaux (sans acteur)
//   « drone un tire sur drone deux char »     ordre qui consomme des acteurs (drones ou chars)
//   « drone un tire sur » puis « drone deux » ordre coupé par une pause, complété ensuite
//   « pause » puis « reprends »         veille : plus rien n'est exécuté jusqu'au mot de réveil
//   « drone un » puis « repos »         désélection (sinon automatique après 10 s sans ordre)
//   « drone un avance de trois cases »  paramètre entier (défaut : 1)
//   « drone deux tourne à gauche de quarante cinq degrés »   choix + décimal (défaut : 90)
//   « drone un va en x deux y moins trois virgule cinq »     coordonnées
//   « drone trois couleur verte »       mot d'une liste -> valeur de l'application
//   « drone un tire sur drone deux et sur drone trois deux fois »   acteurs + entier
//
// Touches (puis Entrée) : p = pause, v = veille, r = reprise,
// i = acteur seul de son type sans le nommer (oui/non) ; au clavier : /p, /v, /r, /i.

#include <voicecontrol/voicecontrol.hpp>

#include <array>
#include <atomic>
#include <csignal>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>   // SetConsoleOutputCP : accents dans la console
#endif

// --- Objets de l'application ------------------------------------------------

enum class Couleur { Rouge, Vert, Bleu };

struct Drone {
    std::string name;
    void avancer(int cases) { say("avance de " + std::to_string(cases) + " case(s)"); }
    void reculer()  { say("recule"); }
    void decoller() { say("decolle"); }
    void atterrir() { say("atterrit"); }
    void tourner(const vc::Term& sens, double degres) { say("tourne a " + sens.name() + " de " + num(degres) + " degres"); }
    void aller(double x, double y) { say("va en (" + num(x) + ", " + num(y) + ")"); }
    void peindre(Couleur c) { say(std::string("devient ") + (c == Couleur::Rouge ? "rouge" : c == Couleur::Vert ? "vert" : "bleu")); }
    void tirerSur(const vc::Actor& cible, int rafales) { say("tire " + std::to_string(rafales) + " fois sur " + cible.name()); }
    void say(const std::string& what) const { std::cout << "  " << name << " " << what << std::endl; }
    static std::string num(double v) {
        std::string s = std::to_string(v);
        s.erase(s.find_last_not_of('0') + 1);
        if (s.back() == '.') s.pop_back();
        return s;
    }
};

struct Camera {
    void avancer() { std::cout << "  camera : travelling avant" << std::endl; }
    void zoomer()  { std::cout << "  camera : zoom" << std::endl; }
};

// --- Déclaration du vocabulaire ---------------------------------------------

static void declare(vc::Vocabulary& v, std::array<Drone, 4>& drones, Camera& camera) {
    // Termes (réutilisables entre ordres et entre types)
    auto& avance   = v.term({"avance", "avancez"});
    auto& recule   = v.term({"recule", "reculez"});
    auto& decolle  = v.term({"décolle", "décollez"});
    auto& atterris = v.term({"atterris", "atterrissez"});
    auto& tourne   = v.term({"tourne à", "tournez à", "tourne", "tournez"});
    auto& gauche   = v.term({"gauche"});
    auto& droite   = v.term({"droite"});
    auto& zoome    = v.term({"zoom", "zoomer", "zoome", "zoomez"});   // "zoome" est inconnu du petit modèle Vosk
    auto& tire     = v.term({"tire sur", "tirez sur"});
    auto& va       = v.term({"va", "allez"});
    auto& x        = v.term({"x"});
    auto& y        = v.term({"y"});
    auto& couleur  = v.term({"couleur", "deviens"});
    auto& urgence  = v.term({"urgence"});

    // Mots de liaison : tolérés entre les paramètres, sans effet
    // (« avance de trois cases », « tire sur drone deux et sur drone trois »)
    v.fillers({"de", "en", "et", "sur", "case", "cases", "mètre", "mètres", "degré", "degrés", "fois"});
    // Vosk écrit souvent « deux » pour « de » : devant une valeur, « deux » est lu
    // de préférence comme « de » (« tourne deux cents degrés » = « de cent degrés »)
    v.homophone("deux", "de");

    // Types déclarés avant les ordres : "tire sur" consomme des drones ou des chars
    auto& drone    = v.actorType(v.term({"drones", "les drones", "tous les drones"}));
    auto& charType = v.actorType(v.term({"chars"}));

    // Type "drone" : ordres déclarés une fois pour tous les drones. Les paramètres
    // des méthodes reçoivent les valeurs de l'ordre (vérifié à la déclaration).
    drone.order({avance, vc::integer(1, 20).orDefault(1)},                  vc::method(&Drone::avancer));
    drone.order({recule},                                                   vc::method(&Drone::reculer));
    drone.order({decolle},                                                  vc::method(&Drone::decoller));
    drone.order({atterris},                                                 vc::method(&Drone::atterrir));
    drone.order({tourne, {gauche, droite}, vc::decimal(0, 360).orDefault(90)}, vc::method(&Drone::tourner));
    drone.order({va, x, vc::decimal(-100, 100), y, vc::decimal(-100, 100)}, vc::method(&Drone::aller));
    drone.order({couleur, vc::oneOf<Couleur>({{{"rouge"}, Couleur::Rouge},
                                              {{"vert", "verte"}, Couleur::Vert},
                                              {{"bleu", "bleue"}, Couleur::Bleu}})}, vc::method(&Drone::peindre));
    drone.order({tire, vc::actors({drone, charType}, vc::atLeast(1)), vc::integer(1, 10).orDefault(1)},
                vc::method(&Drone::tirerSur));

    // Acteurs : Vosk écrit les nombres en lettres, on prévoit les deux formes
    const char* numbers[] = {"un", "deux", "trois", "quatre"};
    for (std::size_t i = 0; i < drones.size(); ++i) {
        std::string n = std::to_string(i + 1);
        drones[i].name = "drone " + n;
        v.actor(drone, v.term({"drone " + n, std::string("drone ") + numbers[i]})).setData(&drones[i]);
    }

    // Type "caméra" à un seul acteur. Par défaut, il faut la nommer : la caméra sait
    // aussi avancer, et « avance » dit après la désélection d'un drone la ferait partir.
    // Pour la piloter sans la nommer : cameraType.setImplicitSingleActor(true);
    auto& cameraType = v.actorType(v.term({"caméras"}));
    cameraType.order({avance}, vc::method(&Camera::avancer));
    cameraType.order({zoome},  vc::method(&Camera::zoomer));
    v.actor(cameraType, v.term({"caméra"})).setData(&camera);

    // Un char : simple cible, sans ordre
    v.actor(charType, v.term({"char"}));

    // Ordres globaux : adressés à l'application, pas à un acteur
    v.order({urgence}, [&drones](const vc::Arguments&) {
        std::cout << "  URGENCE :" << std::endl;
        for (auto& d : drones) d.atterrir();
    });
    v.order({v.term({"coucou"})}, [](const vc::Arguments&) { std::cout << "  Coucou !" << std::endl; });
}

// --- Programme --------------------------------------------------------------

static std::atomic<bool> g_stop{false};

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    bool keyboard = false;
    std::string wavPath;
#ifdef VC_WITH_VOSK
    std::string modelPath = VC_DEFAULT_MODEL_DIR;
#else
    keyboard = true;
#endif
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--texte") keyboard = true;
#ifdef VC_WITH_VOSK
        else if (a == "--wav" && i + 1 < argc) wavPath = argv[++i];
        else if (a == "--model" && i + 1 < argc) modelPath = argv[++i];
#endif
        else {
            std::cerr << "Usage : " << argv[0] << " [--texte] [--wav <fichier.wav>] [--model <dossier>]\n";
            return 2;
        }
    }

    std::array<Drone, 4> drones;
    Camera camera;
    vc::VoiceController ctrl;
    declare(ctrl.vocabulary(), drones, camera);

    // Veille à la voix : les mots sont propres à ce projet (« pause » endort, « reprends » réveille)
    auto& wake = ctrl.vocabulary().term({"reprends", "reprise", "reprends l'écoute"});
    auto& sleep = ctrl.vocabulary().term({"pause", "mets en pause"});
    ctrl.vocabulary().order({sleep}, [&ctrl, &wake](const vc::Arguments&) { ctrl.softPause(wake); });

    // Désélection à la voix (mot propre à ce projet) ; délai de sélection : défaut de la bibliothèque (10 s)
    ctrl.vocabulary().order({ctrl.vocabulary().term({"repos"})}, ctrl.clearTargetsAction());
    ctrl.onTargetsChanged([](const std::vector<const vc::Actor*>& targets) {
        std::cout << "  [selection :";
        for (const vc::Actor* a : targets) std::cout << " " << a->name();
        std::cout << (targets.empty() ? " aucune]" : "]") << std::endl;
    });

    ctrl.onListeningChanged([](vc::ListeningState s) {
        std::cout << (s == vc::ListeningState::Active       ? "  [ecoute active]"
                      : s == vc::ListeningState::SoftPaused ? "  [veille : dites \"reprends\"]"
                                                            : "  [pause : tapez r pour reprendre]")
                  << std::endl;
    });
    // Bouton on/off simulé au clavier (propre à cette interface : chaque touche
    // appelle une seule fonction de la bibliothèque) ; true si la ligne était une commande
    auto button = [&ctrl, &wake](const std::string& key) {
        if (key == "p") ctrl.pause();
        else if (key == "v") ctrl.softPause(wake);
        else if (key == "r") ctrl.resume();
        else if (key == "i") {   // acteur seul de son type sans le nommer : bascule
            ctrl.setImplicitSingleActor(!ctrl.implicitSingleActor());
            std::cout << "  [acteur seul de son type sans le nommer : " << (ctrl.implicitSingleActor() ? "oui" : "non") << "]" << std::endl;
        }
        else return false;
        return true;
    };

    ctrl.onTranscript([](const std::string& t) { std::cout << "Entendu : \"" << t << "\"" << std::endl; });
    ctrl.onUnhandled([](const vc::Rejection& r) {
        using Reason = vc::Rejection::Reason;
        const char* why = r.reason == Reason::Ambiguous     ? "ambigu, nommez un acteur"
                        : r.reason == Reason::NoRecipient   ? "personne ne peut l'executer, nommez un acteur"
                        : r.reason == Reason::MissingParameter ? "parametre manquant (sur qui ? combien ?)"
                                                            : "valeur refusee (hors bornes, ou acteur d un autre type)";
        std::cout << "  \"" << r.words << "\" : " << why << std::endl;
    });

    try {
        if (keyboard) {
            std::cout << "Entrez une phrase (ligne vide pour quitter ; /p /v /r : pause, veille, reprise ; /i : acteur seul sans le nommer) :\n";
            std::string line;
            while (std::cout << "> " && std::getline(std::cin, line) && !line.empty())
                if (line[0] != '/' || !button(line.substr(1))) ctrl.handleText(line);
            return 0;
        }
#ifdef VC_WITH_VOSK
        vc::AudioClip clip;
        if (!wavPath.empty()) clip = vc::readWav(wavPath);

        std::cout << "Chargement du modele " << modelPath << " ..." << std::endl;
        vc::VoskRecognizer::setLogLevel(-1);
        auto recognizer = std::make_unique<vc::VoskRecognizer>(modelPath, static_cast<float>(clip.sampleRate));
        auto& vosk = *recognizer;
        ctrl.setRecognizer(std::move(recognizer));
        std::cout << "Expressions inconnues du modele (jamais entendues) :";
        for (const auto& p : vosk.ignoredPhrases()) std::cout << " \"" << p << "\"";
        std::cout << std::endl;

        if (!wavPath.empty()) {
            ctrl.processAudio(clip);
        } else {
            vc::Microphone mic(clip.sampleRate);
            std::signal(SIGINT, [](int) { g_stop = true; });
            // Le "bouton" tourne sur un autre thread que l'écoute (comme une interface).
            std::thread([&button] {
                for (std::string key; std::getline(std::cin, key);) button(key);
            }).detach();
            std::cout << "Parlez (Ctrl+C pour quitter ; p, v, r, i + Entree : pause, veille, reprise, acteur seul sans le nommer)..." << std::endl;
            ctrl.listen(mic, [] { return !g_stop; });
        }
#endif
    } catch (const std::exception& e) {
        std::cerr << "Erreur : " << e.what() << "\n";
        return 1;
    }
    return 0;
}
