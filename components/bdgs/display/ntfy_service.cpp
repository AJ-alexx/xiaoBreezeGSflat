#include "ntfy_service.h"

#include <stdio.h>
#include <string.h>

namespace flat {
namespace {

bool refused(const HttpReply& reply) {
  return reply.transport && (reply.status == 401 || reply.status == 403);
}
bool accepted(const HttpReply& reply) {
  return reply.transport && reply.status >= 200 && reply.status < 300;
}

void appendJsonString(std::string& output, const std::string& text) {
  output += '"';
  for (const char value : text) {
    const unsigned char c = static_cast<unsigned char>(value);
    if (c == '"' || c == '\\') { output += '\\'; output += value; }
    else if (c == '\n') output += "\\n";
    else if (c == '\r') output += "\\r";
    else if (c == '\t') output += "\\t";
    else if (c < 0x20) {
      char escape[8];
      snprintf(escape, sizeof(escape), "\\u%04x", unsigned(c));
      output += escape;
    } else output += value;  // UTF-8 passes unchanged
  }
  output += '"';
}

}  // namespace

TopicProtection classifyTopicProtection(const HttpReply& anonymousAuth,
                                        const HttpReply& anonymousRead,
                                        const HttpReply& tokenAuth, bool tokenSet) {
  // Readable by anybody as soon as one anonymous request is answered with data.
  if (accepted(anonymousAuth) || accepted(anonymousRead)) return TopicProtection::Public;
  if (!tokenSet || !refused(anonymousAuth) || !refused(anonymousRead)) return TopicProtection::Unverified;
  if (!tokenAuth.transport || tokenAuth.status != 200) return TopicProtection::Unverified;
  std::string compact;
  for (const char c : tokenAuth.body)
    if (c != ' ' && c != '\t' && c != '\r' && c != '\n') compact += c;
  return compact.find("\"success\":true") != std::string::npos ? TopicProtection::Protected
                                                                 : TopicProtection::Unverified;
}

TopicProtection probeTopicProtection(NtfyIo& io, const NtfyTarget& target) {
  const std::string topic = target.server + "/" + target.topic;
  const HttpReply anonymousAuth = io.get(topic + "/auth", "");
  if (accepted(anonymousAuth)) return TopicProtection::Public;
  char since[32];
  snprintf(since, sizeof(since), "%lld", static_cast<long long>(io.epoch()));
  const HttpReply anonymousRead = io.get(topic + "/json?poll=1&since=" + since, "");
  if (accepted(anonymousRead)) return TopicProtection::Public;
  if (target.token.empty() || !refused(anonymousAuth) || !refused(anonymousRead))
    return TopicProtection::Unverified;
  const HttpReply tokenAuth = io.get(topic + "/auth", target.token);
  return classifyTopicProtection(anonymousAuth, anonymousRead, tokenAuth, true);
}

std::string ntfyPublishBody(const std::string& topic, const std::string& title,
                            const std::string& message) {
  std::string body = "{\"topic\":";
  appendJsonString(body, topic);
  body += ",\"title\":";
  appendJsonString(body, title);
  body += ",\"message\":";
  appendJsonString(body, message);
  body += ",\"tags\":[";
  appendJsonString(body, NTFY_REPLY_TAG);
  body += "]}";
  return body;
}

NtfySend ntfyPublish(NtfyIo& io, const NtfyTarget& target, const std::string& title,
                     const std::string& message, int* httpStatus) {
  const std::string body = ntfyPublishBody(target.topic, title, message);
  const size_t errorWaits = sizeof(NTFY_ERROR_WAITS_MS)/sizeof(NTFY_ERROR_WAITS_MS[0]);
  size_t errors = 0;
  int limited = 0;
  for (;;) {
    if (!io.active()) return NtfySend::Cancelled;
    const HttpReply reply = io.post(target.server + "/", target.token, body);
    if (httpStatus) *httpStatus = reply.transport ? reply.status : 0;
    if (accepted(reply)) return NtfySend::Sent;
    uint32_t pause = 0;
    if (reply.transport && reply.status == 429) {
      // The server's rate limit: wait for it instead of losing the message.
      if (limited++ >= NTFY_RATE_LIMIT_RETRIES) return NtfySend::Failed;
      pause = NTFY_RATE_LIMIT_WAIT_MS;
    } else if (!reply.transport || reply.status >= 500) {
      if (errors >= errorWaits) return NtfySend::Failed;
      pause = NTFY_ERROR_WAITS_MS[errors++];
    } else {
      return NtfySend::Failed;  // refused: repeating does not help
    }
    io.wait(pause);
  }
}

NtfySend ntfySendBlocks(NtfyIo& io, const NtfyTarget& target, const std::string& title,
                        const std::vector<std::string>& blocks, bool positions) {
  const std::vector<std::string> parts = ntfyParts(blocks);
  for (size_t i = 0; i < parts.size(); ++i) {
    if (i) io.wait(NTFY_PART_PAUSE_MS);
    int http = 0;
    const NtfySend result = ntfyPublish(io, target, title, parts[i], &http);
    if (result == NtfySend::Sent) continue;
    // After the first delivered part the reader is told that the rest is
    // missing. Never for favourite positions: they are produced again.
    if (result == NtfySend::Failed && i > 0 && !positions && io.active()) {
      char note[160];
      snprintf(note, sizeof(note), "Antwort abgebrochen: Teil %u von %u konnte nicht gesendet "
               "werden. Bitte den Befehl erneut senden.", unsigned(i+1), unsigned(parts.size()));
      ntfyPublish(io, target, title, note);
    }
    return result;
  }
  return NtfySend::Sent;
}

void NtfyResponder::run(NtfyIo& io, NtfyData& data, const NtfyTarget& target,
                        const std::vector<NtfyCommand>& commands) {
  // Each kind of command is answered once per poll, however often it came.
  bool today = false, tomorrow = false, expired = false;
  for (const NtfyCommand& command : commands) {
    if (io.epoch() - command.sent > NTFY_COMMAND_MAX_AGE_SECONDS) { expired = true; continue; }
    switch (command.command) {
      case NoticeCommand::SitesToday: today = true; break;
      case NoticeCommand::SitesTomorrow: tomorrow = true; break;
      case NoticeCommand::FavoritesInform: favorites_.inform(); break;
      case NoticeCommand::FavoritesStop: {
        std::vector<std::string> answer;
        favorites_.stop(answer);
        if (ntfySendBlocks(io, target, "Bodenstation: Favoriten", answer) != NtfySend::Sent)
          data.status("Antwort auf Favoriten stopp nicht gesendet");
        break;
      }
      default: break;
    }
  }
  if (expired && io.active())
    ntfySendBlocks(io, target, "Bodenstation: Antwort",
                   {"Ein Befehl ist \xC3\xA4lter als 15 Minuten und wird nicht mehr ausgef\xC3\xBChrt. "
                    "Bitte erneut senden."});
  for (int day = 0; day < 2; ++day) {
    if (!(day ? tomorrow : today) || !io.active()) continue;
    std::vector<std::string> blocks;
    if (!data.sitesBlocks(day, blocks) || blocks.empty()) {
      blocks.clear();
      blocks.push_back("Fluggel\xC3\xA4nde: Die Gel\xC3\xA4ndedaten sind gerade nicht verf\xC3\xBCgbar "
                       "(Dienst besch\xC3\xA4" "ftigt oder zu wenig freier Speicher). "
                       "Bitte sp\xC3\xA4ter erneut senden.");
    }
    const NtfySend result = ntfySendBlocks(
        io, target, day ? "Bodenstation: Fluggel\xC3\xA4nde morgen"
                        : "Bodenstation: Fluggel\xC3\xA4nde heute", blocks);
    if (result == NtfySend::Failed) data.status("Fluggelaende-Antwort unvollstaendig gesendet");
  }
  if (!io.active()) return;
  if (favorites_.protectionCheckDue(io.nowMs())) {
    const TopicProtection protection = probeTopicProtection(io, target);
    favorites_.protectionResult(protection, io.nowMs());
    if (protection == TopicProtection::Unverified && favorites_.watching())
      data.status("Favoriten pausiert: Themenschutz nicht nachweisbar");
  }
  if (!io.active()) return;
  static FavoriteSightings seen;  // one ntfy task
  data.sightings(seen);
  std::vector<std::string> messages;
  favorites_.step(seen, io.nowMs(), messages);
  if (messages.empty()) { favorites_.delivered(true); return; }
  const NtfySend result = ntfySendBlocks(io, target, "Bodenstation: Favoriten", messages, true);
  favorites_.delivered(result == NtfySend::Sent);
  if (result == NtfySend::Failed)
    data.status("Favoriten-Nachricht nicht gesendet, wird wiederholt");
}

}  // namespace flat
