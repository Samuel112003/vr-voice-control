using System;
using UnityEngine;

public class VoiceSystem : MonoBehaviour {
    const string ObjectType = "object";

    public string sentence = "cube avance";

    IntPtr controller;
    string lastResult = "";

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

        foreach (VoiceControllable controllable in VoiceControllable.All) {
            int result = VoiceControlNative.AddActor(controller, ObjectType, controllable.SpokenForms);
            Debug.Log("Voice actor '" + controllable.id + "': " + (result == 0 ? "OK" : "ERROR"), controllable);
        }

        Debug.Log("Voice system ready (C API version " + VoiceControlNative.vc_api_version() + ")");
    }

    void Update() {
        if (controller == IntPtr.Zero) {
            return;
        }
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
        VoiceControlNative.vc_destroy(controller);
        controller = IntPtr.Zero;
    }
}
