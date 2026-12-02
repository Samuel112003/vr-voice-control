using System;
using System.IO;
using UnityEngine;

public class VoiceSystem : MonoBehaviour {
    const string ObjectType = "object";

    public string sentence = "cube avance";
    public bool useMicrophone = true;
    public string microphoneDevice = "";
    public string modelFolder = "vosk-model-small-fr-0.22";

    string microphoneStatus = "";
    AudioClip microphoneClip;
    string activeDevice;
    int lastPosition;
    short[] shortBuffer;

    IntPtr controller;
    string lastResult = "";

    void Awake()
    {
        VoiceControlNative.AddPluginFolderToSearchPath(Path.Combine(Application.dataPath, "Plugins", "x86_64"));
    }

    void Start() {
        controller = VoiceControlNative.vc_create();
        if (controller == IntPtr.Zero) {
            Debug.LogError("Voice controller could not be created");
            enabled = false;
            return;
        }

        VoiceControlNative.AddActorType(controller, ObjectType, "objets|objet|tout le monde");
        VoiceControlNative.AddOrder(controller, ObjectType, "forward", "avance|avancez|va devant");
        VoiceControlNative.AddOrder(controller, ObjectType, "back", "recule|reculez|va derrière");
        VoiceControlNative.AddOrder(controller, ObjectType, "left", "à gauche|va à gauche|gauche");
        VoiceControlNative.AddOrder(controller, ObjectType, "right", "à droite|va à droite|droite");
        VoiceControlNative.AddOrder(controller, ObjectType, "jump", "saute|sautez");
        VoiceControlNative.AddOrder(controller, ObjectType, "back:2", "recule de deux mètres|recule de 2 mètres|recule de deux|recule de 2");
        VoiceControlNative.AddOrder(controller, ObjectType, "color:red", "en rouge|deviens rouge|rouge");
        VoiceControlNative.AddOrder(controller, ObjectType, "color:blue", "en bleu|deviens bleu|deviens bleue|bleu|bleue");
        VoiceControlNative.AddOrder(controller, ObjectType, "color:green", "en vert|deviens vert|deviens verte|vert|verte");
        VoiceControlNative.AddOrder(controller, ObjectType, "reset", "reviens|reviens à ta place|à ta place|réinitialise|reset");

        foreach (VoiceControllable controllable in VoiceControllable.All) {
            int result = VoiceControlNative.AddActor(controller, ObjectType, controllable.SpokenForms);
            Debug.Log("Voice actor '" + controllable.id + "': " + (result == 0 ? "OK" : "ERROR"), controllable);
        }

        Debug.Log("Voice system ready (C API version " + VoiceControlNative.vc_api_version() + ")");
        if (useMicrophone)
        {
            StartMicrophone();
        }
    }

    void StartMicrophone()
    {
        if (VoiceControlNative.vc_has_speech() == 0)
        {
            microphoneStatus = "Microphone off: DLL built without Vosk";
            Debug.LogWarning(microphoneStatus);
            return;
        }
        if (Microphone.devices.Length == 0)
        {
            microphoneStatus = "Microphone off: no microphone found";
            Debug.LogWarning(microphoneStatus);
            return;
        }

        Debug.Log("Microphones: " + string.Join(" | ", Microphone.devices));
        activeDevice = string.IsNullOrEmpty(microphoneDevice) ? null : microphoneDevice;
        string deviceLabel = activeDevice ?? "default microphone";
        microphoneClip = Microphone.Start(activeDevice, true, 2, 16000);
        if (microphoneClip == null)
        {
            microphoneStatus = "Microphone off: could not start " + deviceLabel;
            Debug.LogWarning(microphoneStatus);
            return;
        }

        string modelPath = Path.Combine(Application.streamingAssetsPath, modelFolder);
        if (VoiceControlNative.LoadSpeechModel(controller, modelPath, microphoneClip.frequency) != 0)
        {
            microphoneStatus = "Microphone off: Vosk model not found in " + modelPath;
            Debug.LogError(microphoneStatus);
            Microphone.End(activeDevice);
            microphoneClip = null;
            return;
        }

        shortBuffer = new short[microphoneClip.samples];
        lastPosition = 0;
        microphoneStatus = "Listening: " + deviceLabel;
        Debug.Log(microphoneStatus);
    }

    void Update() {
        if (controller == IntPtr.Zero) {
            return;
        }
        ReadMicrophone();
        VoiceControlNative.Event ev;
        while (VoiceControlNative.vc_poll(controller, out ev) == 1) {
            string actor = VoiceControlNative.FromUtf8(ev.actor);
            string action = VoiceControlNative.FromUtf8(ev.action);
            VoiceControllable controllable = VoiceControllable.Find(actor);
            if (controllable == null) {
                Debug.LogWarning("No object with id '" + actor + "' in the scene");
                continue;
            }
            Debug.Log(actor + " -> " + action);
            controllable.Execute(action);
        }
    }

    void ReadMicrophone()
    {
        if (microphoneClip == null)
        {
            return;
        }
        int position = Microphone.GetPosition(activeDevice);
        if (position < 0 || position == lastPosition)
        {
            return;
        }
        int count = position - lastPosition;
        if (count < 0)
        {
            count += microphoneClip.samples;
        }

        float[] chunk = new float[count];
        microphoneClip.GetData(chunk, lastPosition);
        for (int i = 0; i < count; i++)
        {
            shortBuffer[i] = (short)(Mathf.Clamp(chunk[i], -1f, 1f) * 32767f);
        }
        lastPosition = position;

        int orders = VoiceControlNative.vc_feed_audio(controller, shortBuffer, count);
        string transcript = VoiceControlNative.LastTranscript(controller);
        if (!string.IsNullOrEmpty(transcript))
        {
            lastResult = "Heard \"" + transcript + "\" -> " + orders + " order(s)";
            Debug.Log(lastResult);
        }
    }

    public void Say(string text) {
        if (controller == IntPtr.Zero) {
            return;
        }
        int count = VoiceControlNative.HandleText(controller, text);
        lastResult = "\"" + text + "\" -> " + count + " order(s)";
        Debug.Log(lastResult);
    }

    void OnGUI() {
        Event current = Event.current;
        bool enterPressed = current.type == EventType.KeyDown
            && (current.keyCode == KeyCode.Return || current.keyCode == KeyCode.KeypadEnter)
            && GUI.GetNameOfFocusedControl() == "VoiceInput";

        GUILayout.BeginArea(new Rect(10, 10, 420, 80), GUI.skin.box);
        GUILayout.BeginHorizontal();
        GUI.SetNextControlName("VoiceInput");
        sentence = GUILayout.TextField(sentence, GUILayout.Width(300));
        bool clicked = GUILayout.Button("Send");
        GUILayout.EndHorizontal();
        GUILayout.Label(microphoneStatus);
        GUILayout.Label(lastResult);
        GUILayout.EndArea();

        if (clicked || enterPressed) {
            Say(sentence);
            if (enterPressed) {
                current.Use();
            }
        }
    }

    void OnDestroy() {
        if (microphoneClip != null)
        {
            Microphone.End(activeDevice);
        }
        VoiceControlNative.vc_destroy(controller);
        controller = IntPtr.Zero;
    }
}
