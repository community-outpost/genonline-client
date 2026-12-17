#include "GameNetwork/PeerTransport/PeerNetwork.h"

#include "GameNetwork/GenOnline/Provider/GenOnlinePluginHost.h"
#include "GameNetwork/PeerTransport/GnsPeerNetwork.h"
#include "GameNetwork/PeerTransport/GnsPeerTransport.h"
#include "GameNetwork/PeerTransport/PluginPeerTransport.h"

#include <memory>
#include <string>

// The transport of the loaded plugin as the shared network of the native build.
class GenOnlinePluginPeerNetwork : public IPeerSharedNetwork
{
public:
	virtual ~GenOnlinePluginPeerNetwork() override {}

	virtual std::string GetName() const override
	{
		return GenOnlinePluginHost::Transport::GetName();
	}

	virtual void SetRelayPolicy(bool bForceRelay) override
	{
		GenOnlinePluginHost::Transport::SetRelayPolicy(bForceRelay);
	}

	virtual void StartSignalling(const char* szPlatformUserID, int64_t userID) override
	{
		GenOnlinePluginHost::Transport::StartSignalling(szPlatformUserID, userID);
	}

	virtual std::unique_ptr<IPeerTransport> MakeTransport(int64_t userID, const char* szPlatformUserID) override
	{
		return std::make_unique<PluginPeerTransport>(GenOnlinePluginHost::Transport::GetPeerTransportApi(), userID, szPlatformUserID);
	}

	virtual int ReceiveShared(int maxPackets, const PeerSharedPacketSink& sink) override
	{
		return PluginPeerTransport::ReceiveShared(GenOnlinePluginHost::Transport::GetPeerTransportApi(), maxPackets, sink);
	}

	virtual bool HasSharedPackets() const override
	{
		return PluginPeerTransport::HasSharedPackets(GenOnlinePluginHost::Transport::GetPeerTransportApi());
	}

	virtual void DisconnectAll() override
	{
		GenOnlinePluginHost::Transport::DisconnectAll();
	}
};

static GenOnlinePluginPeerNetwork s_pluginNetwork;

bool PeerNetworkBackend::EnsureInitialized(int64_t userID, const PeerNetworkConfig& config, IPeerNetworkListener* pListener)
{
	return GnsPeerLibrary::EnsureInitialized(userID, config, pListener);
}

void PeerNetworkBackend::Shutdown()
{
	GnsPeerLibrary::Shutdown();
}

bool PeerNetworkBackend::IsInitialized()
{
	return GnsPeerLibrary::IsInitialized();
}

void PeerNetworkBackend::Tick()
{
	GnsPeerLibrary::Tick();
}

std::unique_ptr<IPeerNetwork> PeerNetworkBackend::CreateNetwork()
{
	return std::make_unique<GnsPeerNetwork>();
}

std::unique_ptr<IPeerTransport> PeerNetworkBackend::MakeTransport(int64_t userID, PeerConnectionId connection)
{
	return std::make_unique<GnsPeerTransport>(userID, static_cast<HSteamNetConnection>(connection));
}

void PeerNetworkBackend::NameConnection(PeerConnectionId connection, int64_t userID)
{
	GnsPeerTransport::NameConnection(static_cast<HSteamNetConnection>(connection), userID);
}

void PeerNetworkBackend::CloseConnection(PeerConnectionId connection, int reason, const char* szDebug)
{
	GnsPeerNetwork::CloseConnection(static_cast<HSteamNetConnection>(connection), reason, szDebug);
}

IPeerSharedNetwork& PeerNetworkBackend::GetSharedNetwork()
{
	return s_pluginNetwork;
}
