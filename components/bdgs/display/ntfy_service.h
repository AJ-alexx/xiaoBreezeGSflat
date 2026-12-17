#pragma once

#include <stdint.h>
#include <string>
#include <vector>
#include "favorite_watch.h"
#include "ntfy_model.h"

namespace flat {

// Everything the ntfy task does with the report and favourite commands,
// without any ESP dependency: the HTTP requests go through NtfyIo, so host
// tests run the real decisions against a simulated server.

constexpr const char* NTFY_REPLY_TAG = "breezegs-reply";
constexpr int64_t NTFY_COMMAND_MAX_AGE_SECONDS = 900;
constexpr uint32_t NTFY_PART_PAUSE_MS = 1000;       // between the parts of one answer
constexpr uint32_t NTFY_RATE_LIMIT_WAIT_MS = 30000;  // after HTTP 429
constexpr int NTFY_RATE_LIMIT_RETRIES = 10;
constexpr uint32_t NTFY_ERROR_WAITS_MS[] = {3000, 10000, 30000};  // network or server error

struct NtfyTarget {
  std::string server, topic, token;
};

struct HttpReply {
  bool transport = false;  // false: no HTTP answer at all (network, TLS, timeout, busy)
  int status = 0;
  std::string body;        // the first bytes of the answer
};

class NtfyIo {
 public:
  virtual ~NtfyIo() {}
  // An empty token sends no Authorization header.
  virtual HttpReply get(const std::string& url, const std::string& token) = 0;
  virtual HttpReply post(const std::string& url, const std::string& token,
                         const std::string& json) = 0;
  virtual uint64_t nowMs() = 0;
  virtual int64_t epoch() = 0;
  virtual void wait(uint32_t ms) = 0;
  // False once the ntfy settings changed or ntfy was switched off.
  virtual bool active() = 0;
};

// Asks the server whether the topic can be read without a login:
//   1. GET <server>/<topic>/auth without credentials,
//   2. GET <server>/<topic>/json?poll=1&since=<now> without credentials (the
//      route subscribers really read),
//   3. GET <server>/<topic>/auth with the stored token.
// Protected needs all of: both anonymous requests refused with 401 or 403,
// and the token accepted with 200 and {"success":true}. The third request
// shows that the refusals come from ntfy's access control and not from
// something that refuses every request. Any anonymous 2xx is Public. Every
// other outcome - no answer, redirect, 404, 429, 5xx, unexpected body, no
// token stored - is Unverified.
//
// This is evidence, not proof: the station cannot see which logged-in users
// may read the topic, nor rules of a proxy in front of the server.
TopicProtection probeTopicProtection(NtfyIo& io, const NtfyTarget& target);
TopicProtection classifyTopicProtection(const HttpReply& anonymousAuth,
                                        const HttpReply& anonymousRead,
                                        const HttpReply& tokenAuth, bool tokenSet);

// JSON body of one published message, tagged as the station's own answer.
std::string ntfyPublishBody(const std::string& topic, const std::string& title,
                            const std::string& message);

enum class NtfySend { Sent, Failed, Cancelled };
// One message with backpressure: HTTP 429 waits and repeats, a network or
// server error repeats three times, any other refusal fails at once.
NtfySend ntfyPublish(NtfyIo& io, const NtfyTarget& target, const std::string& title,
                     const std::string& message, int* httpStatus = nullptr);
// All blocks, as numbered parts when needed, in order and complete. When a
// part cannot be delivered the answer stops there (no gap in the numbering)
// and, if the server still answers, a short notice says so.
NtfySend ntfySendBlocks(NtfyIo& io, const NtfyTarget& target, const std::string& title,
                        const std::vector<std::string>& blocks, bool positions = false);

struct NtfyCommand {
  NoticeCommand command = NoticeCommand::Invalid;
  int64_t sent = 0;
};

class NtfyData {
 public:
  virtual ~NtfyData() {}
  // Blocks of "Fluggelände heute" (0) / "morgen" (1); false: not available now.
  virtual bool sitesBlocks(int day, std::vector<std::string>& blocks) = 0;
  virtual void sightings(FavoriteSightings& sightings) = 0;
  virtual void status(const char* text) = 0;
};

class NtfyResponder {
 public:
  void reset() { favorites_.reset(); }
  bool watching() const { return favorites_.watching(); }
  // Once per poll: answers the commands of that poll, then lets the
  // favourite watch speak.
  void run(NtfyIo& io, NtfyData& data, const NtfyTarget& target,
           const std::vector<NtfyCommand>& commands);
 private:
  FavoriteNotifier favorites_;
};

}  // namespace flat
