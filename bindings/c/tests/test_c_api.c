#include <stdio.h>
#include <string.h>
#include "voicecontrol_c.h"

static int failures = 0;

static void check(int condition, const char* description) {
    printf("%s  %s\n", condition ? "OK    " : "FAILED", description);
    if (!condition) {
        failures++;
    }
}

static void expectEvent(vc_controller* controller, const char* actor, const char* action) {
    vc_event event;
    int got = vc_poll(controller, &event);
    check(got == 1, "an event is queued");
    if (got == 1) {
        printf("        event: actor=%s action=%s\n", event.actor, event.action);
        check(strcmp(event.actor, actor) == 0 && strcmp(event.action, action) == 0,
              "event has the expected actor and action");
    }
}

int main(void) {
    check(vc_api_version() == 1, "vc_api_version returns 1");

    vc_controller* controller = vc_create();
    check(controller != NULL, "vc_create returns a controller");

    vc_event event;
    check(vc_handle_text(NULL, "cube avance") == -1, "NULL controller rejected");
    check(vc_handle_text(controller, NULL) == -1, "NULL text rejected");
    check(vc_handle_text(controller, "cube avance") == 0, "empty vocabulary executes nothing");
    check(vc_poll(NULL, &event) == -1, "poll rejects NULL controller");
    check(vc_poll(controller, NULL) == -1, "poll rejects NULL event");
    check(vc_poll(controller, &event) == 0, "queue starts empty");

    check(vc_add_actor_type(controller, "object", "objets") == 0, "type declared");
    check(vc_add_actor_type(controller, "bad", "") == -1, "empty forms rejected");
    check(vc_add_actor(controller, "unknown", "cube") == -1, "unknown type rejected");
    check(vc_add_actor(controller, "object", "cube|le cube") == 0, "actor cube declared");
    check(vc_add_order(controller, "object", "forward", "avance|avancez") == 0, "order forward declared");
    check(vc_add_order(controller, "object", "left", "va a gauche|gauche") == 0, "order left declared");

    check(vc_handle_text(controller, "cube avance") == 1, "'cube avance' gives 1 order");
    expectEvent(controller, "cube", "forward");
    check(vc_poll(controller, &event) == 0, "queue empty again");

    check(vc_handle_text(controller, "avance") == 1, "'avance' alone goes to the only cube");
    expectEvent(controller, "cube", "forward");

    check(vc_handle_text(controller, "le cube va a gauche") == 1, "multi-word forms work");
    expectEvent(controller, "cube", "left");

    check(vc_add_actor(controller, "object", "sphere|la sphere") == 0, "actor sphere declared");
    check(vc_handle_text(controller, "sphere avance") == 1, "'sphere avance' gives 1 order");
    expectEvent(controller, "sphere", "forward");

    printf("        speech recognition built in: %s\n", vc_has_speech() ? "yes" : "no"); 

    check(vc_load_speech_model(NULL, "model", 16000.0f) == -1, "load rejects NULL controller");
    check(vc_load_speech_model(controller, "does-not-exist", 16000.0f) == -1, "missing model rejected");

    short silence[1600] = { 0 };
    check(vc_feed_audio(NULL, silence, 1600) == -1, "feed rejects NULL controller");
    check(vc_feed_audio(controller, silence, 1600) == 0, "feed without model does nothing");
    check(vc_last_transcript(controller)[0] == '\0', "no transcript yet");

    vc_clear_targets(controller);
    vc_destroy(controller);
    vc_destroy(NULL);
    check(1, "vc_destroy accepts NULL");

    printf(failures == 0 ? "C API: all tests passed\n" : "C API: %d test(s) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
