// Steamworks lobby + P2P (included from main.cpp)
#pragma once
#include "steam/steam_api.h"
#include "steam/isteamnetworkingmessages.h"

struct Packet { int type; State s; float dmg; };   // type: 0 = state, 1 = hit

struct Net {
    CSteamID lobby;
    float sendT = 0;
    CCallResult<Net, LobbyMatchList_t> listCall;
    CCallResult<Net, LobbyCreated_t> createCall;
    CCallResult<Net, LobbyEnter_t> joinCall;
    STEAM_CALLBACK(Net, onSession, SteamNetworkingMessagesSessionRequest_t);

    Net() {   // auto matchmaking: join an open room, otherwise create one
        SteamMatchmaking()->AddRequestLobbyListStringFilter("game", "grad_br", k_ELobbyComparisonEqual);
        SteamMatchmaking()->AddRequestLobbyListDistanceFilter(k_ELobbyDistanceFilterWorldwide);
        listCall.Set(SteamMatchmaking()->RequestLobbyList(), this, &Net::onList);
    }
    ~Net() { if (lobby.IsValid()) SteamMatchmaking()->LeaveLobby(lobby); }

    void onList(LobbyMatchList_t* r, bool fail) {
        if (!fail && r->m_nLobbiesMatching > 0)
            joinCall.Set(SteamMatchmaking()->JoinLobby(SteamMatchmaking()->GetLobbyByIndex(0)), this, &Net::onJoin);
        else
            createCall.Set(SteamMatchmaking()->CreateLobby(k_ELobbyTypePublic, 8), this, &Net::onCreate);
    }
    void onCreate(LobbyCreated_t* r, bool fail) {
        if (fail || r->m_eResult != k_EResultOK) return;
        lobby = r->m_ulSteamIDLobby;
        SteamMatchmaking()->SetLobbyData(lobby, "game", "grad_br");
    }
    void onJoin(LobbyEnter_t* r, bool fail) {
        if (!fail && r->m_EChatRoomEnterResponse == k_EChatRoomEnterResponseSuccess)
            lobby = r->m_ulSteamIDLobby;
    }

    bool isOwner() {
        return lobby.IsValid() && SteamMatchmaking()->GetLobbyOwner(lobby) == SteamUser()->GetSteamID();
    }

    void send(unsigned long long id, const Packet& p, int flags) {
        SteamNetworkingIdentity who;
        who.SetSteamID64(id);
        SteamNetworkingMessages()->SendMessageToUser(who, &p, sizeof p, flags, 0);
    }
    void sendHit(unsigned long long id, float dmg) {
        send(id, {1, me, dmg}, k_nSteamNetworkingSend_Reliable);
    }

    void update() {
        SteamAPI_RunCallbacks();
        SteamNetworkingMessage_t* in[32];
        int n;
        while ((n = SteamNetworkingMessages()->ReceiveMessagesOnChannel(0, in, 32)) > 0)
            for (int i = 0; i < n; i++) {
                if (in[i]->m_cbSize == sizeof(Packet)) {
                    Packet p = *(const Packet*)in[i]->m_pData;
                    unsigned long long id = in[i]->m_identityPeer.GetSteamID64();
                    if (p.type == 1) damage(p.dmg);
                    else {
                        others[id] = {p.s, now};
                        if (lobby.IsValid() && SteamMatchmaking()->GetLobbyOwner(lobby).ConvertToUint64() == id) {
                            if (p.s.zoneT < zoneT - 5) respawn();   // owner restarted the round
                            zoneT = p.s.zoneT;
                        }
                    }
                }
                in[i]->Release();
            }

        for (auto it = others.begin(); it != others.end();)   // drop disconnected players
            if (now - it->second.seen > 5) it = others.erase(it); else ++it;

        if (!lobby.IsValid() || now < sendT) return;
        sendT = now + 0.033f;                                 // 30 updates per second
        me.zoneT = zoneT;
        for (int i = 0; i < SteamMatchmaking()->GetNumLobbyMembers(lobby); i++) {
            CSteamID m = SteamMatchmaking()->GetLobbyMemberByIndex(lobby, i);
            if (m != SteamUser()->GetSteamID())
                send(m.ConvertToUint64(), {0, me, 0}, k_nSteamNetworkingSend_UnreliableNoDelay);
        }
    }
};

void Net::onSession(SteamNetworkingMessagesSessionRequest_t* r) {
    // accept only players who are in our lobby
    for (int i = 0; lobby.IsValid() && i < SteamMatchmaking()->GetNumLobbyMembers(lobby); i++)
        if (SteamMatchmaking()->GetLobbyMemberByIndex(lobby, i) == r->m_identityRemote.GetSteamID())
            SteamNetworkingMessages()->AcceptSessionWithUser(r->m_identityRemote);
}
