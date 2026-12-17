#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

enum class PeerTransportKind
{
	Gns,	///< The peer network of the build, GameNetworkingSockets in the native build.
	Plugin	///< A transport of the loaded plugin.
};

enum class PeerRoute
{
	Disconnected,
	Unknown,	///< The transport could not tell.
	Direct,
	Relayed
};

enum class PeerLogLevel
{
	Debug,
	Release
};

// The send flags, with the values of the GameNetworkingSockets flags.
constexpr int k_peerSendUnreliable = 0;
constexpr int k_peerSendNoNagle = 1;
constexpr int k_peerSendReliable = 8;
constexpr int k_peerSendAutoRestartBrokenSession = 32;
constexpr int k_peerSendUnreliableNoNagle = k_peerSendUnreliable | k_peerSendNoNagle;
constexpr int k_peerSendReliableNoNagle = k_peerSendReliable | k_peerSendNoNagle;
// The send results, with the values of the GameNetworkingSockets EResult.
constexpr int k_peerSendOK = 1;
constexpr int k_peerSendFail = 2;
constexpr int k_peerSendNoConnection = 3;

// The number a peer network gives a connection, 0 for none.
using PeerConnectionId = uint64_t;
constexpr PeerConnectionId k_invalidPeerConnection = 0;

using PeerTransportLogSink = void (*)(PeerLogLevel level, const char* szLine);

// Sets the sink of the peer transport log lines. Without a sink the lines are dropped.
void SetPeerTransportLogSink(PeerTransportLogSink sink);

void PeerTransportLog(PeerLogLevel level, const char* fmt, ...);

// Takes one received packet that starts with its channel byte, with its arrival time in steady_clock ms.
using PeerFrameHandler = std::function<void(const uint8_t* data, uint32_t len, int64_t arrivalMs)>;

// Takes one packet of a queue that several connections share, with its sender. Returns false when it dropped the packet.
using PeerSharedPacketSink = std::function<bool(int64_t senderUserID, const uint8_t* data, uint32_t len, int64_t arrivalMs)>;

class IPeerTransport
{
public:
	virtual ~IPeerTransport() {}

	virtual PeerTransportKind GetKind() const = 0;
	virtual std::string GetLabel() const = 0;	///< The name of the transport for logs and the user interface.

	virtual bool CanSend() const = 0;
	virtual void Close(const char* szReason) = 0;
	/// Drops the connection without closing it, the transport can no longer send then.
	virtual void Forget() = 0;
	/// Sends a packet that starts with its channel byte, returns k_peerSendOK on success.
	virtual int SendFramed(const uint8_t* data, size_t len, int sendFlags) = 0;
	virtual void Flush() = 0;
	/// The reliable bytes that wait to be sent or acknowledged, negative when the transport cannot count them.
	virtual int GetPendingReliableBytes() const { return -1; }

	/// False when the packets of the transport arrive through one queue that all its connections share.
	virtual bool ReceivesPerConnection() const = 0;
	/// Hands up to maxFrames received packets to handler, returns the number taken or -1 without a connection.
	virtual int Receive(int maxFrames, const PeerFrameHandler& handler) = 0;

	virtual int GetLatency() const = 0;	///< The round trip in ms, -1 when unknown.
	virtual PeerRoute GetRoute(bool bPeerConnected) const = 0;
	virtual bool IsIPv4() const = 0;
	virtual bool GetDetailedStats(std::string& text) const = 0;

	/// The number the peer network gives the connection, k_invalidPeerConnection when it has none or numbers none.
	virtual PeerConnectionId GetConnectionId() const { return k_invalidPeerConnection; }
	/// Takes over a connection the peer network numbered, a transport whose network numbers none ignores it.
	virtual void SetConnectionId(PeerConnectionId connection) { (void)connection; }
	/// The address of the peer, false when the transport does not know it or the route goes through a relay.
	virtual bool GetRemoteEndpoint(std::string& ip, uint16_t& port) const
	{
		(void)ip;
		(void)port;
		return false;
	}
};

inline const char* PeerRouteText(PeerRoute route)
{
	switch (route)
	{
	case PeerRoute::Direct:
		return "Direct";
	case PeerRoute::Relayed:
		return "Relayed";
	case PeerRoute::Disconnected:
		return "(disconnected)";
	default:
		return "(unknown)";
	}
}

// Holds the transport of one peer connection. Replacing or destroying the transport never closes it.
class PeerTransportSlot
{
public:
	PeerTransportSlot() {}
	explicit PeerTransportSlot(std::unique_ptr<IPeerTransport> transport)
		: m_transport(std::move(transport))
	{
	}

	IPeerTransport* Get() const { return m_transport.get(); }
	IPeerTransport* operator->() const { return m_transport.get(); }

	bool Is(PeerTransportKind kind) const
	{
		return m_transport != nullptr && m_transport->GetKind() == kind;
	}

	/// Closes the connection of the transport when it can send, true when it closed one.
	bool CloseIfOpen(const char* szReason)
	{
		if (m_transport == nullptr || !m_transport->CanSend())
		{
			return false;
		}

		m_transport->Close(szReason);
		return true;
	}

private:
	std::unique_ptr<IPeerTransport> m_transport;
};
