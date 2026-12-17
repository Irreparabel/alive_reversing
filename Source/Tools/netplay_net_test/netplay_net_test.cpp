#include <gmock/gmock.h>

// Nach gtest: enet.h zieht auf Windows windows.h herein.
#include <enet/enet.h>

TEST(Enet, VerbindetZweiHostsUeberLoopback) {
    ASSERT_EQ(0, enet_initialize());
    ENetAddress a{}; enet_address_set_host(&a, "127.0.0.1"); a.port = 0;
    ENetHost* server = enet_host_create(&a, 1, 1, 0, 0);
    ASSERT_NE(nullptr, server);
    ENetAddress bound{}; enet_socket_get_address(server->socket, &bound);
    ENetHost* client = enet_host_create(nullptr, 1, 1, 0, 0);
    ASSERT_NE(nullptr, client);
    ENetAddress to{}; enet_address_set_host(&to, "127.0.0.1"); to.port = bound.port;
    ASSERT_NE(nullptr, enet_host_connect(client, &to, 1, 0));
    bool serverSaw = false, clientSaw = false;
    for (int i = 0; i < 200 && !(serverSaw && clientSaw); ++i) {
        ENetEvent e;
        while (enet_host_service(server, &e, 5) > 0) serverSaw |= e.type == ENET_EVENT_TYPE_CONNECT;
        while (enet_host_service(client, &e, 5) > 0) clientSaw |= e.type == ENET_EVENT_TYPE_CONNECT;
    }
    EXPECT_TRUE(serverSaw); EXPECT_TRUE(clientSaw);
    enet_host_destroy(client); enet_host_destroy(server); enet_deinitialize();
}

int main(int argc, char* argv[])
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
