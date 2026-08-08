#pragma once

#include <optional>
#include <string_view>

enum class MessageTone {
    Calm,
    Motivational,
    Humor
};

std::string_view MessageToneToString(MessageTone tone);
std::optional<MessageTone> ParseMessageTone(std::string_view value);
std::string_view MessageToneLabel(MessageTone tone);
