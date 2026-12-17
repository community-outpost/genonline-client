#pragma once

#include "GameNetwork/PeerTransport/PeerNetwork.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <steam/steamnetworkingtypes.h>

class GnsSignalingClient;

// Owns the process-wide GameNetworkingSockets library lifetime.
class GnsPeerLibrary
{
public:
	// Inits once with userID's identity; stays up until Shutdown (a new login always follows a full teardown).
	// Takes the STUN servers and the log level of config. The listener gets the connection changes until Shutdown.
	// Returns false on failure; caller must not create a listen socket/connection in that case.
	static bool EnsureInitialized(int64_t userID, const PeerNetworkConfig& config, IPeerNetworkListener* pListener);

	// Tears the library down. Safe to call when not initialized.
	static void Shutdown();

	static bool IsInitialized() { return s_bInitialized; }

	// Drives SteamNetworkingSockets()->RunCallbacks(), independent of the network lifetime.
	static void Tick();

private:
	static bool s_bInitialized;
};

// The GameNetworkingSockets side of one lobby: the listen socket, the custom signalling and the connection settings.
class GnsPeerNetwork : public IPeerNetwork
{
public:
	GnsPeerNetwork();
	virtual ~GnsPeerNetwork() override;

	GnsPeerNetwork(const GnsPeerNetwork&) = delete;
	GnsPeerNetwork& operator=(const GnsPeerNetwork&) = delete;

	virtual PeerTransportKind GetKind() const override { return PeerTransportKind::Gns; }

	/// Creates the signalling client over the channel and the listen socket. The channel must outlive the network.
	virtual bool Init(const PeerNetworkConfig& config, IPeerSignalChannel* pChannel) override;

	virtual const PeerNetworkConfig& GetConfig() const override { return m_config; }
	HSteamListenSocket GetListenSocket() const { return m_hListenSock; }

	/// Sets the TURN credentials of the next connections and of the listen socket.
	virtual void SetTurnCredentials(const std::string& strUsername, const std::string& strToken) override;

	/// Starts a connection to the user over custom signalling, invalid on failure.
	virtual PeerConnectionId Connect(int64_t remoteUserID, int virtualPortRemote, bool bRelay, bool bRetryTimeouts) override;

	/// Applies the timeouts and the ICE settings of the pair to an incoming connection before it is accepted.
	void ApplyIncomingSetup(HSteamNetConnection hConnection, int64_t userID, const PeerIncomingSetup& setup);

	/// Keeps an incoming connection of a user that has no connection on this side yet, a newer one replaces it.
	void HoldIncoming(int64_t userID, HSteamNetConnection hConnection);
	void ForgetHeldIncoming(HSteamNetConnection hConnection);
	/// Hands over the held incoming connection of the user, invalid when there is none.
	virtual PeerConnectionId TakeHeldIncoming(int64_t userID) override;
	virtual void AcceptHeldIncoming(PeerConnectionId connection, int64_t userID, const PeerIncomingSetup& setup) override;

	/// Sends the queued signals and dispatches the received ones. Call it on the main thread.
	virtual void Poll() override;

	virtual void CloseListenSocket() override;

	static void CloseConnection(HSteamNetConnection hConnection, int reason, const char* szDebug);

private:
	bool CreateListenSocket();

	PeerNetworkConfig m_config;
	std::unique_ptr<GnsSignalingClient> m_pSignaling;
	HSteamListenSocket m_hListenSock = k_HSteamListenSocket_Invalid;
	std::map<int64_t, HSteamNetConnection> m_heldIncoming;	///< Incoming connections of users this side has not started yet.
};
