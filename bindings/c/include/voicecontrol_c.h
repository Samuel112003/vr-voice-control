#pragma once

#if defined(_WIN32)
  #ifdef VC_C_API_BUILD
    #define VC_C_API __declspec(dllexport)
  #else
    #define VC_C_API __declspec(dllimport)
  #endif
#else
  #define VC_C_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vc_controller vc_controller;

VC_C_API int vc_api_version(void);

VC_C_API vc_controller* vc_create(void);

VC_C_API void vc_destroy(vc_controller* controller);

VC_C_API int vc_add_actor_type(vc_controller* controller, const char* type, const char* forms);

VC_C_API int vc_add_actor(vc_controller* controller, const char* type, const char* forms);

VC_C_API int vc_add_order(vc_controller* controller, const char* type, const char* action, const char* forms);

VC_C_API int vc_handle_text(vc_controller* controller, const char* text);

VC_C_API void vc_clear_targets(vc_controller* controller);

typedef struct vc_event {
    const char* actor;
    const char* action;
    const char* target;
    const char* choice;
    float value;
    int has_value;
} vc_event;

VC_C_API int vc_poll(vc_controller* controller, vc_event* out);

VC_C_API int vc_has_speech(void);

VC_C_API int vc_load_speech_model(vc_controller* controller, const char* model_path, float sample_rate);

VC_C_API int vc_feed_audio(vc_controller* controller, const short* samples, int count);

VC_C_API const char* vc_last_transcript(vc_controller* controller);

#ifdef __cplusplus
}
#endif
