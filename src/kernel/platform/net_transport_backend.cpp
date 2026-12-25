// Online co-op transport over libdatachannel (net_transport_backend.h).
#include "net_transport_backend.h"

#include <rtc/rtc.hpp>

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>

#include "net_codec_backend.h"

namespace kernel {
namespace net {

namespace {

constexpr const char* kLabelReliable = "aom-rel";
constexpr const char* kLabelUnreliable = "aom-unrel";

// What libdatachannel's threads report. Each carries the generation of the connection it came from, so a late
// callback of a closed connection is never taken for its successor in the same peer id.
struct RawEvent {
    enum class Kind : uint8_t { ChannelOpen, ChannelClosed, PeerFailed, Message };
    Kind kind = Kind::Message;
    int peer = -1;
    uint32_t generation = 0;
    Channel channel = Channel::Reliable;
    std::vector<uint8_t> data;
};

struct EventQueue {
    std::mutex m;
    std::deque<RawEvent> q;
    void push(RawEvent e) {
        std::lock_guard<std::mutex> lock(m);
        q.push_back(std::move(e));
    }
};

struct Peer {
    std::shared_ptr<rtc::PeerConnection> pc;
    std::mutex m;  // guards channels (a guest's arrive on a libdatachannel thread) and gathered
    std::condition_variable cv;
    std::array<std::shared_ptr<rtc::DataChannel>, 2> channels;
    bool gathered = false;
    uint32_t generation = 0;
    // Game thread only.
    uint8_t openMask = 0;
    bool open = false;
    bool closed = false;
};

}  // namespace

struct NetTransport::Impl {
    Role role = Role::Host;
    bool started = false;
    rtc::Configuration config;
    int gatherTimeoutMs = 5000;
    std::shared_ptr<EventQueue> queue = std::make_shared<EventQueue>();
    std::array<std::shared_ptr<Peer>, kMaxPeers> peers;
    std::array<uint32_t, kMaxPeers> generations{};

    void wireChannel(int id, const std::shared_ptr<Peer>& peer, const std::shared_ptr<rtc::DataChannel>& dc) {
        const Channel ch = dc->label() == kLabelUnreliable ? Channel::Unreliable : Channel::Reliable;
        const uint32_t gen = peer->generation;
        {
            std::lock_guard<std::mutex> lock(peer->m);
            peer->channels[static_cast<int>(ch)] = dc;
        }
        std::weak_ptr<EventQueue> wq = queue;
        dc->onOpen([wq, id, gen, ch] {
            if (auto q = wq.lock())
                q->push(RawEvent{RawEvent::Kind::ChannelOpen, id, gen, ch, {}});
        });
        dc->onClosed([wq, id, gen, ch] {
            if (auto q = wq.lock())
                q->push(RawEvent{RawEvent::Kind::ChannelClosed, id, gen, ch, {}});
        });
        dc->onMessage([wq, id, gen, ch](rtc::message_variant msg) {
            const auto* bin = std::get_if<rtc::binary>(&msg);
            auto q = wq.lock();
            if (!bin || bin->empty() || !q)
                return;
            RawEvent e{RawEvent::Kind::Message, id, gen, ch, {}};
            e.data.resize(bin->size());
            std::memcpy(e.data.data(), bin->data(), bin->size());
            q->push(std::move(e));
        });
        // A channel can be open before its callback is set.
        if (dc->isOpen())
            queue->push(RawEvent{RawEvent::Kind::ChannelOpen, id, gen, ch, {}});
    }

    std::shared_ptr<Peer> newPeer(int id) {
        auto p = std::make_shared<Peer>();
        p->generation = ++generations[id];
        p->pc = std::make_shared<rtc::PeerConnection>(config);
        std::weak_ptr<Peer> wp = p;
        p->pc->onGatheringStateChange([wp](rtc::PeerConnection::GatheringState s) {
            auto peer = wp.lock();
            if (!peer || s != rtc::PeerConnection::GatheringState::Complete)
                return;
            std::lock_guard<std::mutex> lock(peer->m);
            peer->gathered = true;
            peer->cv.notify_all();
        });
        std::weak_ptr<EventQueue> wq = queue;
        const uint32_t gen = p->generation;
        p->pc->onStateChange([wq, id, gen](rtc::PeerConnection::State s) {
            if (s != rtc::PeerConnection::State::Failed && s != rtc::PeerConnection::State::Closed &&
                s != rtc::PeerConnection::State::Disconnected)
                return;
            if (auto q = wq.lock())
                q->push(RawEvent{RawEvent::Kind::PeerFailed, id, gen, Channel::Reliable, {}});
        });
        peers[id] = p;
        return p;
    }

    bool waitGathered(Peer& p) {
        std::unique_lock<std::mutex> lock(p.m);
        return p.cv.wait_for(lock, std::chrono::milliseconds(gatherTimeoutMs), [&] { return p.gathered; });
    }

    // Serialises the gathered local description; empty on a timeout.
    std::string gatheredDescription(Peer& p) {
        if (!waitGathered(p))
            return {};
        const auto desc = p.pc->localDescription();
        return desc ? std::string(*desc) : std::string();
    }

    void dropPeer(int id) {
        std::shared_ptr<Peer> p = std::move(peers[id]);
        if (!p)
            return;
        std::array<std::shared_ptr<rtc::DataChannel>, 2> chans;
        {
            std::lock_guard<std::mutex> lock(p->m);
            chans = p->channels;
        }
        try {
            for (auto& dc : chans)
                if (dc) {
                    dc->resetCallbacks();
                    dc->close();
                }
            if (p->pc) {
                p->pc->resetCallbacks();
                p->pc->close();
            }
        } catch (const std::exception&) {
        }
    }
};

NetTransport::NetTransport() : impl_(std::make_unique<Impl>()) {}
NetTransport::~NetTransport() {
    shutdown();
}

Role NetTransport::role() const {
    return impl_->role;
}

bool NetTransport::start(Role role, const TransportConfig& config) {
    shutdown();
    Impl& I = *impl_;
    I.role = role;
    I.config = rtc::Configuration{};
    for (const std::string& s : config.iceServers) {
        try {
            I.config.iceServers.emplace_back(s);
        } catch (const std::exception&) {
            return false;
        }
    }
    if (!config.bindAddress.empty())
        I.config.bindAddress = config.bindAddress;
    I.config.maxMessageSize = kMaxMessage;
    I.gatherTimeoutMs = config.gatherTimeoutMs;
    I.started = true;
    return true;
}

void NetTransport::shutdown() {
    Impl& I = *impl_;
    for (int i = 0; i < kMaxPeers; ++i)
        I.dropPeer(i);
    {
        std::lock_guard<std::mutex> lock(I.queue->m);
        I.queue->q.clear();
    }
    I.started = false;
}

int NetTransport::hostCreateOffer(std::string& offer) {
    Impl& I = *impl_;
    if (!I.started || I.role != Role::Host)
        return -1;
    int id = -1;
    for (int i = 0; i < kMaxPeers && id < 0; ++i)
        if (!I.peers[i])
            id = i;
    if (id < 0)
        return -1;
    try {
        std::shared_ptr<Peer> p = I.newPeer(id);
        rtc::DataChannelInit unrel;
        unrel.reliability.unordered = true;
        unrel.reliability.maxRetransmits = 0;
        I.wireChannel(id, p, p->pc->createDataChannel(kLabelReliable));
        I.wireChannel(id, p, p->pc->createDataChannel(kLabelUnreliable, unrel));
        offer = I.gatheredDescription(*p);
    } catch (const std::exception&) {
        offer.clear();
    }
    if (offer.empty()) {
        I.dropPeer(id);
        return -1;
    }
    return id;
}

bool NetTransport::hostAcceptAnswer(int peer, const std::string& answer) {
    Impl& I = *impl_;
    if (I.role != Role::Host || peer < 0 || peer >= kMaxPeers || !I.peers[peer])
        return false;
    try {
        I.peers[peer]->pc->setRemoteDescription(rtc::Description(answer, rtc::Description::Type::Answer));
    } catch (const std::exception&) {
        return false;
    }
    return true;
}

bool NetTransport::guestAcceptOffer(const std::string& offer, std::string& answer) {
    Impl& I = *impl_;
    if (!I.started || I.role != Role::Guest)
        return false;
    I.dropPeer(0);
    answer.clear();
    try {
        std::shared_ptr<Peer> p = I.newPeer(0);
        std::weak_ptr<Peer> wp = p;
        Impl* impl = &I;
        p->pc->onDataChannel([impl, wp](std::shared_ptr<rtc::DataChannel> dc) {
            if (auto peer = wp.lock())
                impl->wireChannel(0, peer, dc);
        });
        p->pc->setRemoteDescription(rtc::Description(offer, rtc::Description::Type::Offer));
        answer = I.gatheredDescription(*p);
    } catch (const std::exception&) {
        answer.clear();
    }
    if (answer.empty()) {
        I.dropPeer(0);
        return false;
    }
    return true;
}

bool NetTransport::send(int peer, Channel channel, const uint8_t* data, size_t size) {
    Impl& I = *impl_;
    if (peer < 0 || peer >= kMaxPeers || !I.peers[peer] || size == 0 || size > kMaxMessage)
        return false;
    Peer& p = *I.peers[peer];
    if (p.closed || !(p.openMask & (1u << static_cast<int>(channel))))
        return false;
    std::shared_ptr<rtc::DataChannel> dc;
    {
        std::lock_guard<std::mutex> lock(p.m);
        dc = p.channels[static_cast<int>(channel)];
    }
    if (!dc)
        return false;
    try {
        return dc->send(reinterpret_cast<const std::byte*>(data), size);
    } catch (const std::exception&) {
        return false;
    }
}

bool NetTransport::isOpen(int peer) const {
    const Impl& I = *impl_;
    return peer >= 0 && peer < kMaxPeers && I.peers[peer] && I.peers[peer]->open && !I.peers[peer]->closed;
}

void NetTransport::closePeer(int peer) {
    if (peer >= 0 && peer < kMaxPeers)
        impl_->dropPeer(peer);
}

bool NetTransport::poll(TransportEvent& out) {
    Impl& I = *impl_;
    for (;;) {
        RawEvent e;
        {
            std::lock_guard<std::mutex> lock(I.queue->m);
            if (I.queue->q.empty())
                return false;
            e = std::move(I.queue->q.front());
            I.queue->q.pop_front();
        }
        if (e.peer < 0 || e.peer >= kMaxPeers || !I.peers[e.peer])
            continue;
        Peer& p = *I.peers[e.peer];
        if (e.generation != p.generation || p.closed)
            continue;
        switch (e.kind) {
        case RawEvent::Kind::ChannelOpen:
            p.openMask |= static_cast<uint8_t>(1u << static_cast<int>(e.channel));
            if (p.openMask != 3 || p.open)
                continue;
            p.open = true;
            out = TransportEvent{TransportEvent::Kind::Open, e.peer, Channel::Reliable, {}};
            return true;
        case RawEvent::Kind::ChannelClosed:
        case RawEvent::Kind::PeerFailed:
            p.closed = true;
            out = TransportEvent{TransportEvent::Kind::Closed, e.peer, Channel::Reliable, {}};
            return true;
        case RawEvent::Kind::Message:
            out = TransportEvent{TransportEvent::Kind::Message, e.peer, e.channel, std::move(e.data)};
            return true;
        }
    }
}

}  // namespace net
}  // namespace kernel
