#include "message_tone.hpp"

std::string_view MessageToneToString(MessageTone tone) {
    switch (tone) {
        case MessageTone::Calm:
            return "calm";
        case MessageTone::Motivational:
            return "motivational";
        case MessageTone::Humor:
            return "humor";
    }
}

std::optional<MessageTone> ParseMessageTone(std::string_view value) {
    if (value == "calm") {
        return MessageTone::Calm;
    }
    if (value == "motivational") {
        return MessageTone::Motivational;
    }
    if (value == "humor") {
        return MessageTone::Humor;
    }
    return std::nullopt;
}

std::string_view MessageToneLabel(MessageTone tone) {
    switch (tone) {
        case MessageTone::Calm:
            return "Спокойный";
        case MessageTone::Motivational:
            return "Мотивирующий";
        case MessageTone::Humor:
            return "Юмор";
    }
}
