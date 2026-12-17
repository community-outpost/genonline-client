#pragma once

#include "GameNetwork/PeerTransport/PeerNetworkConfig.h"
#include "GameNetwork/PeerTransport/PeerSignalChannel.h"
#include "GameNetwork/PeerTransport/PeerTransport.h"

#include <cstdint>
#include <memory>
#include <string>

class IPeerNetwork;

// A connection that the network listener found by its number.
struct PeerConnectionRef
{
	int64_t key = -1;	///< The key the listener files the connection under.
	int64_t userID = -1;	///< The user the connection is for.
	PeerConnectionId connection = k_invalidPeerConnection;	///< The connection the listener holds for the key.
};

// The states a connection of the peer network reports on its way up.
enum class PeerConnectionProgress
{
	Connecting,
	FindingRoute,
	Connected
};

// How a connection ended. The network already closed the local end.
struct PeerConnectionEnd
{
	int endReason = 0;	///< The end reason of the network, an ESteamNetConnectionEnd in the native build.
	bool closedOnPurpose = false;	///< The peer closed it on purpose, not to negotiate a new connection and not as a rejection.
	bool wasError = false;	///< The connection failed, it did not close cleanly.
};

struct PeerIncomingSetup
{
	bool retryTimeouts = false;	///< The connection takes the timeouts of a retry.
	bool directOnly = false;	///< The step of the pair is direct, the connection drops the TURN servers of the listen socket.
	int stepAttempt = 0;
};

// Takes the connection changes of the peer network on the main thread. The online provider implements it and keeps the
// policy: its connection map, retries, the connection order and the lobby.
class IPeerNetworkListener
{
public:
	virtual ~IPeerNetworkListener() {}

	/// The network that takes the status changes, nullptr while there is none. The change is ignored then.
	virtual IPeerNetwork* GetActiveNetwork() = 0;
	virtual bool FindConnection(PeerConnectionId connection, PeerConnectionRef& peer) = 0;
	virtual void OnConnectionEnded(const PeerConnectionRef& peer, const PeerConnectionEnd& end) = 0;
	/// An incoming connection of the peer passed the identity check. Returns false when the listener rejected it,
	/// it closed the connection then.
	virtual bool OnIncomingConnection(const PeerConnectionRef& peer, PeerConnectionId connection, const char* szDescription) = 0;
	virtual PeerIncomingSetup GetIncomingSetup(const PeerConnectionRef& peer) = 0;
	virtual void OnStateChanged(const PeerConnectionRef& peer, PeerConnectionProgress state) = 0;
};

// The peer network of one lobby: it starts and accepts the numbered connections of its transports and reports their
// changes to the listener of the backend. The service signals for it through the signal channel.
class IPeerNetwork
{
public:
	virtual ~IPeerNetwork() {}

	virtual PeerTransportKind GetKind() const = 0;

	/// Starts listening for the peers over the channel. The channel must outlive the network.
	virtual bool Init(const PeerNetworkConfig& config, IPeerSignalChannel* pChannel) = 0;
	virtual const PeerNetworkConfig& GetConfig() const = 0;

	/// Sets the TURN credentials of the next connections and of the incoming ones.
	virtual void SetTurnCredentials(const std::string& strUsername, const std::string& strToken) = 0;

	/// Starts a connection to the user, k_invalidPeerConnection on failure.
	virtual PeerConnectionId Connect(int64_t remoteUserID, int virtualPortRemote, bool bRelay, bool bRetryTimeouts) = 0;

	/// Hands over the incoming connection the user started before this side, k_invalidPeerConnection when there is none.
	virtual PeerConnectionId TakeHeldIncoming(int64_t userID) = 0;
	virtual void AcceptHeldIncoming(PeerConnectionId connection, int64_t userID, const PeerIncomingSetup& setup) = 0;

	/// Sends the queued signals and dispatches the received ones. Call it on the main thread.
	virtual void Poll() = 0;

	/// Stops taking incoming connections and closes the ones that wait.
	virtual void CloseListenSocket() = 0;
};

// A peer network that addresses its peers by user and hands every received packet to one queue that all its
// connections share. The service names it in the plugin steps of the connection order.
class IPeerSharedNetwork
{
public:
	virtual ~IPeerSharedNetwork() {}

	/// The transport name this client offers to the service, empty when the network cannot carry packets.
	virtual std::string GetName() const = 0;
	/// Sets the relay policy of the connections that start after the call.
	virtual void SetRelayPolicy(bool bForceRelay) = 0;
	virtual void StartSignalling(const char* szPlatformUserID, int64_t userID) = 0;
	virtual std::unique_ptr<IPeerTransport> MakeTransport(int64_t userID, const char* szPlatformUserID) = 0;
	/// Takes up to maxPackets packets of the shared queue and hands each to sink, returns the number the sink took.
	virtual int ReceiveShared(int maxPackets, const PeerSharedPacketSink& sink) = 0;
	virtual bool HasSharedPackets() const = 0;
	virtual void DisconnectAll() = 0;
};

// The peer networks of this build. The native build links GameNetworkingSockets and the plugin host, another build
// links its own implementation of these calls.
class PeerNetworkBackend
{
public:
	/// Inits once with the identity of the user and stays up until Shutdown. The listener gets the connection changes
	/// until Shutdown. Returns false on failure, no network may start then.
	static bool EnsureInitialized(int64_t userID, const PeerNetworkConfig& config, IPeerNetworkListener* pListener);
	/// Safe to call when not initialized.
	static void Shutdown();
	static bool IsInitialized();
	/// Runs the connection callbacks, independent of the lifetime of a network.
	static void Tick();

	static std::unique_ptr<IPeerNetwork> CreateNetwork();
	/// The transport of a numbered connection of the user, without a connection for k_invalidPeerConnection.
	static std::unique_ptr<IPeerTransport> MakeTransport(int64_t userID, PeerConnectionId connection);
	/// Names the connection after the user in the logs of the network.
	static void NameConnection(PeerConnectionId connection, int64_t userID);
	static void CloseConnection(PeerConnectionId connection, int reason, const char* szDebug);

	static IPeerSharedNetwork& GetSharedNetwork();
};
