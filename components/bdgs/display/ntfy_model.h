#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace flat {

constexpr size_t NTFY_TEXT_BYTES = 1000;
constexpr uint64_t NTFY_ALTERNATE_MS = 15000;
enum class NoticeCommand { Message, Stop, Help, Invalid };

struct ParsedNotice {
  NoticeCommand command = NoticeCommand::Invalid;
  uint64_t durationMs = 0;
  bool alternate = false;
  std::string text;
  std::string error;
};

struct Notice {
  char text[NTFY_TEXT_BYTES+1] = {};
  uint64_t startedMs = 0, durationMs = 0;
  uint32_t revision = 0;
  bool alternate = false, visible = false;
};

ParsedNotice parseNotice(const std::string& input);
bool noticeVisible(const Notice& notice, uint64_t nowMs);
std::vector<std::string> noticeLines(const char* text, size_t columns);
bool validNtfyServer(const char* server);
bool validNtfyTopic(const char* topic);
const char* ntfyHelp();

}
