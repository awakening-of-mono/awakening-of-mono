#pragma once
// Online co-op invite codes (docs/online_protocol.md, Invite codes): one end's gathered WebRTC description as a line
// of text the players send each other themselves. Pure data. A code comes from outside, so every field is checked
// before it is written into a description.
#include <cstdint>
#include <string>

namespace kernel {
namespace net {

enum class InviteKind : uint8_t { Invite = 1, Reply = 2 };
enum class InviteError : uint8_t {
    None,
    NotACode,
    Damaged,
    WrongVersion,
    NotAnInvite,  // a reply where an invite belongs
    OwnInvite,    // the host's own invite where its reply belongs
    OtherHost,    // another host's invite where a reply belongs
    OtherInvite,  // a reply to another invite
    CutShort      // the end is missing
};

struct Invite {
    InviteKind kind = InviteKind::Invite;
    // Names the invite; a reply carries the tag of the invite it answers.
    uint32_t tag = 0;
    std::string description;
    int format = 2;  // of the code; a reply is written in its invite's, which that game can read
};

// The tag of a host's description: 0 when it has no ICE credentials.
uint32_t inviteTagOf(const std::string& description);

// Empty when the description lacks what a code carries (ICE credentials, a SHA-256 fingerprint, a candidate).
std::string encodeInvite(const Invite& invite);

// Finds the code inside `text`: what a chat puts around it or into it (line breaks, spaces, quote marks) is skipped,
// and of several codes the last that fits counts. `expectedTag` is checked when a reply is expected.
InviteError decodeInvite(const std::string& text, InviteKind expected, uint32_t expectedTag, Invite& out);

}  // namespace net
}  // namespace kernel
