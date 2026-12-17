#include <gtest/gtest.h>

#include "Precompiled/PreRTS.h"
#include "GameNetwork/GenOnline/NetworkMesh.h"

#include <memory>
#include <string>
#include <vector>

namespace
{
	struct SentFrame
	{
		std::vector<uint8_t> bytes;
		int sendFlags = 0;
	};

	// A transport of another build, such as the WebRTC transport of a wasm client, that keeps what the mesh sends.
	class FakeTransport : public IPeerTransport
	{
	public:
		explicit FakeTransport(std::vector<SentFrame>& sent)
			: m_sent(sent)
		{
		}

		virtual PeerTransportKind GetKind() const override { return PeerTransportKind::Plugin; }
		virtual std::string GetLabel() const override { return "FAKE"; }
		virtual bool CanSend() const override { return true; }
		virtual void Close(const char* szReason) override { (void)szReason; }
		virtual void Forget() override {}
		virtual int SendFramed(const uint8_t* data, size_t len, int sendFlags) override
		{
			SentFrame frame;
			frame.bytes.assign(data, data + len);
			frame.sendFlags = sendFlags;
			m_sent.push_back(frame);
			return k_peerSendOK;
		}
		virtual void Flush() override {}
		virtual bool ReceivesPerConnection() const override { return false; }
		virtual int Receive(int maxFrames, const PeerFrameHandler& handler) override
		{
			(void)maxFrames;
			(void)handler;
			return 0;
		}
		virtual int GetLatency() const override { return 20; }
		virtual PeerRoute GetRoute(bool bPeerConnected) const override
		{
			(void)bPeerConnected;
			return PeerRoute::Direct;
		}
		virtual bool IsIPv4() const override { return true; }
		virtual bool GetDetailedStats(std::string& text) const override
		{
			(void)text;
			return false;
		}

	private:
		std::vector<SentFrame>& m_sent;
	};

	class FakeSharedNetwork : public IPeerSharedNetwork
	{
	public:
		virtual std::string GetName() const override { return "FAKE"; }
		virtual void SetRelayPolicy(bool bForceRelay) override { (void)bForceRelay; }
		virtual void StartSignalling(const char* szPlatformUserID, int64_t userID) override
		{
			(void)szPlatformUserID;
			(void)userID;
		}
		virtual std::unique_ptr<IPeerTransport> MakeTransport(int64_t userID, const char* szPlatformUserID) override
		{
			lastUserID = userID;
			lastPlatformUserID = szPlatformUserID;
			return std::make_unique<FakeTransport>(sent);
		}
		virtual int ReceiveShared(int maxPackets, const PeerSharedPacketSink& sink) override
		{
			(void)maxPackets;
			(void)sink;
			return 0;
		}
		virtual bool HasSharedPackets() const override { return false; }
		virtual void DisconnectAll() override {}

		std::vector<SentFrame> sent;
		int64_t lastUserID = -1;
		std::string lastPlatformUserID;
	};
}

TEST(GenOnlinePeerTransportSeam, ConnectionUsesTheTransportOfTheInjectedNetwork)
{
	FakeSharedNetwork network;
	PlayerConnection connection(42, network, "platform-42");

	EXPECT_EQ(network.lastUserID, 42);
	EXPECT_EQ(network.lastPlatformUserID, "platform-42");
	EXPECT_TRUE(connection.UsesPluginTransport());
	EXPECT_EQ(connection.GetTransportLabel(), "FAKE");
	EXPECT_TRUE(connection.CanSend());
}

TEST(GenOnlinePeerTransportSeam, SelectFrameKeepsItsWireBytes)
{
	FakeSharedNetwork network;
	PlayerConnection connection(42, network, "platform-42");

	connection.SendSelect(MeshReconnectPolicy::LinkKind::Plugin, 0x01020304);

	ASSERT_EQ(network.sent.size(), 1u);
	const std::vector<uint8_t> expected = { static_cast<uint8_t>(ENetworkChannel::NETWORK_CHANNEL_SELECT), 1, 0x04, 0x03, 0x02, 0x01 };
	EXPECT_EQ(network.sent[0].bytes, expected);
	EXPECT_EQ(network.sent[0].sendFlags, k_peerSendReliable);
}

TEST(GenOnlinePeerTransportSeam, AnticheatFrameStartsWithItsChannel)
{
	FakeSharedNetwork network;
	PlayerConnection connection(42, network, "platform-42");

	const uint8_t payload[3] = { 0xAA, 0xBB, 0xCC };
	connection.SendACPacket(payload, sizeof(payload));

	ASSERT_EQ(network.sent.size(), 1u);
	const std::vector<uint8_t> expected = { static_cast<uint8_t>(ENetworkChannel::NETWORK_CHANNEL_AC), 0xAA, 0xBB, 0xCC };
	EXPECT_EQ(network.sent[0].bytes, expected);
	EXPECT_EQ(network.sent[0].sendFlags, k_peerSendReliable);
}

TEST(GenOnlinePeerTransportSeam, SharedTransportIgnoresConnectionNumbers)
{
	FakeSharedNetwork network;
	PlayerConnection connection(42, network, "platform-42");

	connection.SetConnectionId(7);

	EXPECT_EQ(connection.GetConnectionId(), k_invalidPeerConnection);
	std::string ip;
	uint16_t port = 0;
	EXPECT_FALSE(connection.GetRemoteEndpoint(ip, port));
}

TEST(GenOnlinePeerTransportSeam, BackendTransportKeepsTheConnectionNumber)
{
	PlayerConnection connection(42, static_cast<PeerConnectionId>(9));

	EXPECT_FALSE(connection.UsesPluginTransport());
	EXPECT_EQ(connection.GetConnectionId(), 9u);
	connection.SetConnectionId(11);
	EXPECT_EQ(connection.GetConnectionId(), 11u);
	connection.ForgetTransport();
	EXPECT_EQ(connection.GetConnectionId(), k_invalidPeerConnection);
}

TEST(GenOnlinePeerTransportSeam, SendFlagsKeepTheirWireValues)
{
	EXPECT_EQ(k_peerSendUnreliableNoNagle, 1);
	EXPECT_EQ(k_peerSendReliable, 8);
	EXPECT_EQ(k_peerSendReliableNoNagle, 9);
	EXPECT_EQ(k_peerSendReliable | k_peerSendAutoRestartBrokenSession, 40);
}
