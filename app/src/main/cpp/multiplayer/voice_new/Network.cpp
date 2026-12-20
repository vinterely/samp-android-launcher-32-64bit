#include "../main.h"
#include "../game/game.h"
#include "../net/netgame.h"

#include "Network.h"
#include <poll.h>
#include <cerrno>

extern CNetGame *pNetGame;

bool Network::Init() noexcept
{
    if(Network::initStatus)
        return false;

    Log("[sv:dbg:network:init] : module initializing...");

    Network::socketHandle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if(Network::socketHandle == INVALID_SOCKET) return false;

    if (const int sendBufferSize { kSendBufferSize }, recvBufferSize { kRecvBufferSize };
            setsockopt(Network::socketHandle, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const void*>
            (&sendBufferSize), sizeof(sendBufferSize)) == SOCKET_ERROR ||
            setsockopt(Network::socketHandle, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const void*>
            (&recvBufferSize), sizeof(recvBufferSize)) == SOCKET_ERROR)
    {
        close(socketHandle);
        socketHandle = INVALID_SOCKET;
        return false;
    }

    // call the function so no need raknet file
    /*RakNet::AddConnectCallback(Network::OnRaknetConnect);
    RakNet::AddReceiveCallback(Network::OnRaknetReceive);
    RakNet::AddRpcCallback(Network::OnRaknetRpc);
    RakNet::AddDisconnectCallback(Network::OnRaknetDisconnect);*/

    Network::connectionStatus = ConnectionStatus::Disconnected;

    Log("[sv:dbg:network:init] : module initialized");

    Network::initStatus = true;

    return true;
}

void Network::Free() noexcept
{
    if(!Network::initStatus)
        return;

    Log("[sv:dbg:network:free] : module releasing...");

    Network::connectionStatus = ConnectionStatus::Disconnected;

    if(Network::voiceThread.joinable())
        Network::voiceThread.join();

    close(Network::socketHandle);
    Network::socketHandle = INVALID_SOCKET;

    Network::serverIp.clear();
    Network::serverKey = NULL;

    /*ZeroMemory(Network::inputVoicePacket.GetData(),  Network::inputVoicePacket.GetSize());
    ZeroMemory(Network::outputVoicePacket.GetData(), Network::outputVoicePacket.GetSize());*/
    memset(Network::inputVoicePacket.GetData(), 0, Network::inputVoicePacket.GetSize());
    memset(Network::outputVoicePacket.GetData(), 0, Network::outputVoicePacket.GetSize());

    std::lock_guard<std::mutex> lock(controlQueueMutex);
    for(auto & packet : Network::controlQueue) {
        delete packet;
    }
    Network::controlQueue.clear();

    while(!Network::voiceQueue.empty())
        Network::voiceQueue.pop();

    Log("[sv:dbg:network:free] : module released");

    Network::initStatus = false;
}

bool Network::SendControlPacket(const uint16_t packet, const void *dataAddr, const uint16_t dataSize) noexcept
{
    if(Network::connectionStatus != ConnectionStatus::Connected)
        return false;

    RakNet::BitStream bsSend;

    bsSend.Write<uint8_t>(kRaknetPacketId);

    bsSend.Write<uint16_t>(packet);
    bsSend.Write<uint16_t>(dataSize);

    if(dataAddr != nullptr && dataSize != 0)
    {
        bsSend.Write(static_cast<const char *>(dataAddr), dataSize);
    }

    return pNetGame->GetRakClient()->Send(&bsSend, HIGH_PRIORITY, RELIABLE, 0);
}

bool Network::SendVoicePacket(const void *dataAddr, const uint16_t dataSize) noexcept
{
    if(dataAddr == nullptr || dataSize == 0 || dataSize > kMaxVoiceDataSize)
        return false;

    if(Network::connectionStatus != ConnectionStatus::Connected)
        return false;

    Network::outputVoicePacket->length = dataSize;
    Network::outputVoicePacket->CalcHash();

    std::memcpy(Network::outputVoicePacket->data, dataAddr, dataSize);

    const auto voicePacketAddr = reinterpret_cast<const char*>(&Network::outputVoicePacket);
    const auto voicePacketSize = static_cast<int>(Network::outputVoicePacket->GetFullSize());

    const auto sended = send(Network::socketHandle, voicePacketAddr, voicePacketSize, NULL);

    ++Network::outputVoicePacket->packid;

    return sended == voicePacketSize;
}

void Network::EndSequence() noexcept
{
    if (!Network::initStatus)
        return;

    Network::outputVoicePacket->packid = NULL;
}

ControlPacket* Network::ReceiveControlPacket() noexcept
{
    std::lock_guard<std::mutex> lock(controlQueueMutex);
    if(!Network::initStatus || Network::controlQueue.empty())
        return nullptr;

    auto controlPacket = Network::controlQueue.front();
    Network::controlQueue.pop_front();

    return controlPacket;
}

VoicePacketContainerPtr Network::ReceiveVoicePacket() noexcept
{
    if(!Network::initStatus || Network::voiceQueue.empty())
        return nullptr;

    auto voicePacket = std::move(*Network::voiceQueue.front());
    Network::voiceQueue.pop();

    return voicePacket;
}

std::size_t Network::AddConnectCallback(ConnectCallback callback) noexcept
{
    if(!Network::initStatus)  return -1;

    Network::connectCallbacks.emplace_back(callback);
    return Network::connectCallbacks.size() - 1;
}

std::size_t Network::AddSvConnectCallback(SvConnectCallback callback) noexcept
{
    if(!Network::initStatus) return -1;

    Network::svConnectCallbacks.emplace_back(std::move(callback));
    return Network::svConnectCallbacks.size() - 1;
}

std::size_t Network::AddSvInitCallback(SvInitCallback callback) noexcept
{
    if(!Network::initStatus) return -1;

    Network::svInitCallbacks.emplace_back(std::move(callback));
    return Network::svInitCallbacks.size() - 1;
}

std::size_t Network::AddDisconnectCallback(DisconnectCallback callback) noexcept
{
    if(!Network::initStatus) return -1;


    Network::disconnectCallbacks.emplace_back(std::move(callback));
    return Network::disconnectCallbacks.size() - 1;
}


void Network::VoiceThread() noexcept
{
    VoicePacket keepAlivePacket;
    Timer::time_t keepAliveLastTime { NULL };

    //ZeroMemory(&keepAlivePacket, sizeof(keepAlivePacket));
    memset(&keepAlivePacket, 0, sizeof(keepAlivePacket));

    keepAlivePacket.svrkey = Network::serverKey;
    keepAlivePacket.packet = SV::VoicePacketType::keepAlive;
    keepAlivePacket.packid = NULL;
    keepAlivePacket.length = NULL;
    keepAlivePacket.sender = NULL;
    keepAlivePacket.stream = NULL;
    keepAlivePacket.CalcHash();

    while(true)
    {
        const auto curStatus = Network::connectionStatus.load();

        if(curStatus == ConnectionStatus::Disconnected) break;

        // Sending keep-alive packets...
        // -----------------------------------------------------------------

        const auto curTime = Timer::Get();

        if(curTime - keepAliveLastTime >= kKeepAliveInterval)
        {
            send(Network::socketHandle, reinterpret_cast<const char *>(&keepAlivePacket),
                 sizeof(keepAlivePacket), NULL);

            keepAliveLastTime = curTime;
        }

        // Receiving voice packets...
        // -----------------------------------------------------------------

        if(curStatus != ConnectionStatus::Connected)
        {
            SleepForMilliseconds(100);
            continue;
        }

        pollfd fd{socketHandle, POLLIN, 0};
        if (poll(&fd, 1, 25) <= 0) continue;
        const auto received = recv(Network::socketHandle,
                                   static_cast<char*>(Network::inputVoicePacket.GetData()),
                                   Network::inputVoicePacket.GetSize(), MSG_DONTWAIT);

        if(received == SOCKET_ERROR) {
            if (errno == EBADF || errno == ENOTSOCK) break;
            SleepForMilliseconds(10);
            continue;
        }

        if(received < static_cast<decltype(received)>(sizeof(VoicePacket)))
            continue;

        if(!Network::inputVoicePacket->CheckHeader()) continue;
        if(received != Network::inputVoicePacket->GetFullSize()) continue;
        if (inputVoicePacket->packet != SV::VoicePacketType::voicePacket ||
            inputVoicePacket->sender >= MAX_PLAYERS || !inputVoicePacket->length) continue;

        Network::voiceQueue.try_emplace(MakeVoicePacketContainer(Network::inputVoicePacket));
    }
}

void Network::OnRaknetConnect(const char *ip, const uint32_t port) noexcept
{
    if(!Network::initStatus)
        return;

    Log("[dbg:raknet:client:connect] : connecting to game server '*.*.*.*:****'...", ip, port);

    if (connectionStatus != ConnectionStatus::Disconnected) OnRaknetDisconnect();
    Network::serverIp = ip;

    if(Network::connectionStatus == ConnectionStatus::Disconnected)
    {
        for(const auto& connectCallback : Network::connectCallbacks)
        {
            if(connectCallback != nullptr)
                connectCallback(Network::serverIp, port);
        }
    }

    Network::connectionStatus = ConnectionStatus::RNConnecting;

    Log("[dbg:raknet:client:connect] : connected");
}

bool Network::OnRaknetRpc(const int id, RakNet::BitStream& parameters) noexcept
{
    if(!Network::initStatus || id != kRaknetConnectRcpId)
        return true;

    if(Network::svConnectCallbacks.empty())
        return true;

    SV::ConnectPacket stData {};

    for(const auto& svConnectCallback : Network::svConnectCallbacks)
    {
        if(svConnectCallback != nullptr)
            svConnectCallback(stData);
    }

    parameters.Write(reinterpret_cast<const char*>(&stData), sizeof(stData));

    Log("[sv:dbg:network:connect] : raknet connecting... "
        "(version:%hhu;micro:%hhu)", stData.version, stData.micro);

    return true;
}

bool Network::OnRaknetReceive(Packet* packet) noexcept
{
    if (!initStatus || !packet || !packet->data || packet->length < 5 ||
        packet->data[0] != kRaknetPacketId) return false;

    RakNet::BitStream bs(packet->data, packet->length, false);
    bs.IgnoreBits(8);
    auto controlPacketPtr = std::make_unique<ControlPacket>();
    if (!bs.Read(controlPacketPtr->packet) || !bs.Read(controlPacketPtr->length) ||
        packet->length - 5 != controlPacketPtr->length) return false;
    // Stream names in the variable-length payload must terminate even on older servers.
    controlPacketPtr->data = new uint8_t[controlPacketPtr->length + 1]();
    if (controlPacketPtr->length &&
        !bs.Read(reinterpret_cast<char*>(controlPacketPtr->data), controlPacketPtr->length)) return false;

    switch(controlPacketPtr->packet)
    {
        case SV::ControlPacketType::serverInfo:
        {
            if (connectionStatus != ConnectionStatus::RNConnecting || voiceThread.joinable()) return false;
            const auto& stData = *reinterpret_cast<SV::ServerInfoPacket*>(controlPacketPtr->data);
            if(controlPacketPtr->length != sizeof(stData)) return false;

            Log("[sv:dbg:network:serverInfo] : connecting to voiceserver "
                "'*.*.*.*:%hu'...", stData.serverPort);

            sockaddr_in serverAddress {};

            serverAddress.sin_family = AF_INET;
            // RakNet has already resolved the game hostname. Use the connected peer's IPv4 address.
            serverAddress.sin_addr.s_addr = packet->playerId.binaryAddress;
            if (serverAddress.sin_addr.s_addr == INADDR_NONE || !serverAddress.sin_addr.s_addr ||
                !stData.serverPort) return false;
            serverAddress.sin_port = htons(stData.serverPort);

            if (connect(Network::socketHandle, reinterpret_cast<const sockaddr*>(&serverAddress),
                        sizeof(serverAddress)) == SOCKET_ERROR)
            {
                Log("[sv:err:network:serverInfo] : connect error.");
                return false;
            }

            Network::serverKey = stData.serverKey;

            Network::outputVoicePacket->svrkey = Network::serverKey;
            Network::outputVoicePacket->packet = SV::VoicePacketType::voicePacket;
            Network::outputVoicePacket->packid = NULL;
            Network::outputVoicePacket->length = NULL;
            Network::outputVoicePacket->sender = NULL;
            Network::outputVoicePacket->stream = NULL;
            Network::outputVoicePacket->CalcHash();

            Network::connectionStatus = ConnectionStatus::SVConnecting;

            try {
                voiceThread = std::thread(Network::VoiceThread);
            } catch (const std::system_error&) {
                connectionStatus = ConnectionStatus::RNConnecting;
                LogVoice("Voice receiver unavailable");
            }
        }
            break;
        case SV::ControlPacketType::pluginInit:
        {
            if (connectionStatus != ConnectionStatus::SVConnecting) return false;
            const auto& stData = *reinterpret_cast<SV::PluginInitPacket*>(controlPacketPtr->data);
            if(controlPacketPtr->length != sizeof(stData)) return false;

            Log("[sv:dbg:network:pluginInit] : plugin init packet "
                "(bitrate:%u;mute:%hhu)", stData.bitrate, stData.mute);

            for(const auto& svInitCallback : Network::svInitCallbacks)
            {
                if(svInitCallback != nullptr)
                    svInitCallback(stData);
            }

            Network::connectionStatus = ConnectionStatus::Connected;
        }
            break;
        default:
        {
            std::lock_guard<std::mutex> lock(controlQueueMutex);
            if (connectionStatus == ConnectionStatus::Connected && controlQueue.size() < 512)
                controlQueue.push_back(controlPacketPtr.release());
        }
    }

    return false;
}

void Network::OnRaknetDisconnect() noexcept
{
    if(!Network::initStatus)
        return;

    Log("[sv:dbg:network:disconnect] : raknet disconnected");

    if(Network::connectionStatus != ConnectionStatus::Disconnected)
    {
        for(const auto& disconnectCallback : Network::disconnectCallbacks)
        {
            if(disconnectCallback != nullptr)
                disconnectCallback();
        }
    }

    Network::connectionStatus = ConnectionStatus::Disconnected;

    if(Network::voiceThread.joinable())
        Network::voiceThread.join();

    Network::serverIp.clear();
    Network::serverKey = NULL;

    /*ZeroMemory(Network::inputVoicePacket.GetData(), Network::inputVoicePacket.GetSize());
    ZeroMemory(Network::outputVoicePacket.GetData(), Network::outputVoicePacket.GetSize());*/
    memset(Network::inputVoicePacket.GetData(), 0, Network::inputVoicePacket.GetSize());
    memset(Network::outputVoicePacket.GetData(), 0, Network::outputVoicePacket.GetSize());

    std::lock_guard<std::mutex> lock(controlQueueMutex);
    for(auto & packet : Network::controlQueue) {
        delete packet;
    }
    Network::controlQueue.clear();

    while (!Network::voiceQueue.empty())
        Network::voiceQueue.pop();
}