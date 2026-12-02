#include "voicecontrol_c.h"
#include "voicecontrol/voicecontrol.hpp"

#include <deque>
#include <map>
#include <new>
#include <string>
#include <vector>

struct PendingEvent {
    std::string actor;
    std::string action;
    std::string target;
    std::string choice;
    float value = 0.0f;
    bool hasValue = false;
};

struct vc_controller {
    vc::VoiceController controller;
    std::deque<PendingEvent> queue;
    PendingEvent current;
    std::map<std::string, vc::ActorType*> types;
};

namespace {

const char* orNull(const std::string& text) {
    return text.empty() ? nullptr : text.c_str();
}

std::vector<std::string> splitForms(const std::string& forms) {
    std::vector<std::string> result;
    std::string current;
    for (char c : forms) {
        if (c == '|') {
            if (!current.empty()) {
                result.push_back(current);
            }
            current.clear();
        } else {
            current += c;
        }
    }
    if (!current.empty()) {
        result.push_back(current);
    }
    return result;
}

vc::ActorAction queueAction(vc_controller* controller, const std::string& action) {
    return [controller, action](const vc::Actor& actor, const vc::Arguments& args) {
        PendingEvent event;
        event.actor = actor.name();
        event.action = action;
        if (!args.actors.empty()) {
            event.target = args.actors.front()->name();
        }
        if (!args.terms.empty()) {
            event.choice = args.terms.front()->name();
        }
        controller->queue.push_back(std::move(event));
    };
}

vc::ActorType* findType(vc_controller* controller, const char* type) {
    auto it = controller->types.find(type);
    return it == controller->types.end() ? nullptr : it->second;
}

}

int vc_api_version(void) {
    return 1;
}

vc_controller* vc_create(void) {
    return new (std::nothrow) vc_controller();
}

void vc_destroy(vc_controller* controller) {
    delete controller;
}

int vc_add_actor_type(vc_controller* controller, const char* type, const char* forms) {
    if (controller == nullptr || type == nullptr || forms == nullptr) {
        return -1;
    }
    try {
        auto& vocabulary = controller->controller.vocabulary();
        auto& term = vocabulary.term(splitForms(forms));
        controller->types[type] = &vocabulary.actorType(term);
        return 0;
    } catch (...) {
        return -1;
    }
}

int vc_add_actor(vc_controller* controller, const char* type, const char* forms) {
    if (controller == nullptr || type == nullptr || forms == nullptr) {
        return -1;
    }
    vc::ActorType* actorType = findType(controller, type);
    if (actorType == nullptr) {
        return -1;
    }
    try {
        auto& vocabulary = controller->controller.vocabulary();
        vocabulary.actor(*actorType, vocabulary.term(splitForms(forms)));
        return 0;
    } catch (...) {
        return -1;
    }
}

int vc_add_order(vc_controller* controller, const char* type, const char* action, const char* forms) {
    if (controller == nullptr || type == nullptr || action == nullptr || forms == nullptr) {
        return -1;
    }
    vc::ActorType* actorType = findType(controller, type);
    if (actorType == nullptr) {
        return -1;
    }
    try {
        auto& term = controller->controller.vocabulary().term(splitForms(forms));
        actorType->order({term}, queueAction(controller, action));
        return 0;
    } catch (...) {
        return -1;
    }
}

int vc_handle_text(vc_controller* controller, const char* text) {
    if (controller == nullptr || text == nullptr) {
        return -1;
    }
    try {
        return static_cast<int>(controller->controller.handleText(text).size());
    } catch (...) {
        return -1;
    }
}

void vc_clear_targets(vc_controller* controller) {
    if (controller != nullptr) {
        controller->controller.clearTargets();
    }
}

int vc_poll(vc_controller* controller, vc_event* out) {
    if (controller == nullptr || out == nullptr) {
        return -1;
    }
    if (controller->queue.empty()) {
        return 0;
    }
    controller->current = std::move(controller->queue.front());
    controller->queue.pop_front();
    out->actor = controller->current.actor.c_str();
    out->action = controller->current.action.c_str();
    out->target = orNull(controller->current.target);
    out->choice = orNull(controller->current.choice);
    out->value = controller->current.value;
    out->has_value = controller->current.hasValue ? 1 : 0;
    return 1;
}
