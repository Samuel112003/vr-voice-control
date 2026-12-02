using System;
using System.Runtime.InteropServices;
using System.Text;

public static class VoiceControlNative {
    const string Dll = "voicecontrol_c";

    [StructLayout(LayoutKind.Sequential)]
    public struct Event {
        public IntPtr actor;
        public IntPtr action;
        public IntPtr target;
        public IntPtr choice;
        public float value;
        public int hasValue;
    }

    [DllImport(Dll)] public static extern int vc_api_version();
    [DllImport(Dll)] public static extern IntPtr vc_create();
    [DllImport(Dll)] public static extern void vc_destroy(IntPtr controller);
    [DllImport(Dll)] public static extern void vc_clear_targets(IntPtr controller);
    [DllImport(Dll)] public static extern int vc_poll(IntPtr controller, out Event ev);
    [DllImport(Dll)] static extern int vc_add_actor_type(IntPtr controller, byte[] type, byte[] forms);
    [DllImport(Dll)] static extern int vc_add_actor(IntPtr controller, byte[] type, byte[] forms);
    [DllImport(Dll)] static extern int vc_add_order(IntPtr controller, byte[] type, byte[] action, byte[] forms);
    [DllImport(Dll)] static extern int vc_handle_text(IntPtr controller, byte[] text);

    public static int AddActorType(IntPtr controller, string type, string forms) {
        return vc_add_actor_type(controller, ToUtf8(type), ToUtf8(forms));
    }

    public static int AddActor(IntPtr controller, string type, string forms) {
        return vc_add_actor(controller, ToUtf8(type), ToUtf8(forms));
    }

    public static int AddOrder(IntPtr controller, string type, string action, string forms) {
        return vc_add_order(controller, ToUtf8(type), ToUtf8(action), ToUtf8(forms));
    }

    public static int HandleText(IntPtr controller, string text) {
        return vc_handle_text(controller, ToUtf8(text));
    }

    public static string FromUtf8(IntPtr pointer) {
        if (pointer == IntPtr.Zero) {
            return null;
        }
        int length = 0;
        while (Marshal.ReadByte(pointer, length) != 0) {
            length++;
        }
        byte[] bytes = new byte[length];
        Marshal.Copy(pointer, bytes, 0, length);
        return Encoding.UTF8.GetString(bytes);
    }

    static byte[] ToUtf8(string text) {
        return Encoding.UTF8.GetBytes(text + "\0");
    }
}
