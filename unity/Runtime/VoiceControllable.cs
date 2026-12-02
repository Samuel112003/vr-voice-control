using System.Collections.Generic;
using UnityEngine;

public class VoiceControllable : MonoBehaviour {
    public string id;
    public string otherNames;
    public float step = 1f;
    public float speed = 2f;
    public float jumpSpeed = 4f;

    static readonly Dictionary<string, VoiceControllable> registry = new Dictionary<string, VoiceControllable>();

    Rigidbody body;
    Vector3 velocity;
    float remainingTime;

    public static IEnumerable<VoiceControllable> All {
        get { return registry.Values; }
    }

    public string SpokenForms {
        get { return string.IsNullOrEmpty(otherNames) ? id : id + "|" + otherNames; }
    }

    void Awake() {
        body = GetComponent<Rigidbody>();
    }

    void OnEnable() {
        if (string.IsNullOrEmpty(id)) {
            Debug.LogWarning(gameObject.name + " has a VoiceControllable with no id", this);
            return;
        }
        if (registry.ContainsKey(id)) {
            Debug.LogWarning("The id '" + id + "' is used twice", this);
        }
        registry[id] = this;
    }

    void OnDisable() {
        if (!string.IsNullOrEmpty(id) && registry.ContainsKey(id) && registry[id] == this) {
            registry.Remove(id);
        }
    }

    public static VoiceControllable Find(string wantedId) {
        VoiceControllable found;
        return registry.TryGetValue(wantedId, out found) ? found : null;
    }

    public void Execute(string action) {
        switch (action) {
            case "forward": Move(ViewForward()); break;
            case "back": Move(-ViewForward()); break;
            case "left": Move(-ViewRight()); break;
            case "right": Move(ViewRight()); break;
            case "jump": Jump(); break;
            default: Debug.LogWarning(id + " does not know the action '" + action + "'", this); break;
        }
    }

    void Move(Vector3 direction) {
        velocity = direction * speed;
        remainingTime = step / speed;
    }

    void Jump() {
        if (body != null && !body.isKinematic) {
            body.AddForce(Vector3.up * jumpSpeed, ForceMode.VelocityChange);
        } else {
            transform.position += Vector3.up * step;
        }
    }

    void FixedUpdate() {
        if (remainingTime <= 0f) {
            return;
        }
        float dt = Mathf.Min(Time.fixedDeltaTime, remainingTime);
        remainingTime -= Time.fixedDeltaTime;

        if (body != null && !body.isKinematic) {
            Vector3 horizontal = remainingTime > 0f ? velocity : Vector3.zero;
            body.velocity = new Vector3(horizontal.x, body.velocity.y, horizontal.z);
        } else if (body != null) {
            body.MovePosition(body.position + velocity * dt);
        } else {
            transform.position += velocity * dt;
        }
    }

    static Vector3 ViewForward() {
        Camera view = Camera.main;
        if (view == null) {
            return Vector3.forward;
        }
        Vector3 forward = view.transform.forward;
        forward.y = 0f;
        return forward.sqrMagnitude > 0.0001f ? forward.normalized : Vector3.forward;
    }

    static Vector3 ViewRight() {
        return Vector3.Cross(Vector3.up, ViewForward());
    }
}
