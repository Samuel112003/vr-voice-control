using System.Collections.Generic;
using UnityEngine;
using System.Globalization;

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
    Vector3 startPosition;
    Quaternion startRotation;
    Renderer targetRenderer;
    Material startMaterial;

    public static IEnumerable<VoiceControllable> All {
        get { return registry.Values; }
    }

    public string SpokenForms {
        get { return string.IsNullOrEmpty(otherNames) ? id : id + "|" + otherNames; }
    }

    void Awake()
    {
        body = GetComponent<Rigidbody>();
        startPosition = transform.position;
        startRotation = transform.rotation;
        targetRenderer = GetComponentInChildren<Renderer>();
        if (targetRenderer != null)
        {
            startMaterial = targetRenderer.sharedMaterial;
        }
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

    public void Execute(string action)
    {
        string name = action;
        string argument = null;
        int colon = action.IndexOf(':');
        if (colon >= 0)
        {
            name = action.Substring(0, colon);
            argument = action.Substring(colon + 1);
        }

        switch (name)
        {
            case "forward": Move(ViewForward(), Distance(argument)); break;
            case "back": Move(-ViewForward(), Distance(argument)); break;
            case "left": Move(-ViewRight(), Distance(argument)); break;
            case "right": Move(ViewRight(), Distance(argument)); break;
            case "jump": Jump(); break;
            case "color": SetColor(argument); break;
            case "reset": ResetToStart(); break;
            default: Debug.LogWarning(id + " does not know the action '" + action + "'", this); break;
        }
    }

    float Distance(string argument)
    {
        float distance;
        if (argument != null && float.TryParse(argument, NumberStyles.Float, CultureInfo.InvariantCulture, out distance))
        {
            return distance;
        }
        return step;
    }

    void SetColor(string colorName)
    {
        Renderer target = targetRenderer;
        if (target == null)
        {
            Debug.LogWarning(id + " has no Renderer to color", this);
            return;
        }
        switch (colorName)
        {
            case "red": target.material.color = Color.red; break;
            case "blue": target.material.color = new Color(0.2f, 0.4f, 1f); break;
            case "green": target.material.color = Color.green; break;
            default: Debug.LogWarning(id + " does not know the color '" + colorName + "'", this); break;
        }
    }

    void Move(Vector3 direction, float distance)
    {
        velocity = direction * speed;
        remainingTime = distance / speed;
    }
    
    void Jump() {
        if (body != null && !body.isKinematic) {
            body.AddForce(Vector3.up * jumpSpeed, ForceMode.VelocityChange);
        } else {
            transform.position += Vector3.up * step;
        }
    }

    public void ResetToStart()
    {
        remainingTime = 0f;
        if (body != null && !body.isKinematic)
        {
            body.velocity = Vector3.zero;
            body.angularVelocity = Vector3.zero;
        }
        if (body != null)
        {
            body.position = startPosition;
            body.rotation = startRotation;
        }
        transform.SetPositionAndRotation(startPosition, startRotation);
        if (targetRenderer != null && startMaterial != null)
        {
            targetRenderer.sharedMaterial = startMaterial;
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
