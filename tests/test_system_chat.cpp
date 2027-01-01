int runChatStoreTests(int argc, char** argv);
int runChatSearchTests(int argc, char** argv);
int runChatShellTests(int argc, char** argv);
int runChatRenderTests(int argc, char** argv, int shard, int shards);
int runChatSidebarTests(int argc, char** argv);
int runChatUnreadTests(int argc, char** argv);
int runChatMessagesTests(int argc, char** argv, int shard, int shards);
int runChatNetworkTests(int argc, char** argv);
int runChatComposerTests(int argc, char** argv);
int runChatControllerTests(int argc, char** argv);
int runChatReactionsTests(int argc, char** argv);

int runChatTests(int argc, char** argv, int shard, int shards) {
    if (shards <= 1 || shard < 0 || shard >= shards) {
        int rc = 0;
        rc |= runChatRenderTests(argc, argv, 0, 1);
        rc |= runChatMessagesTests(argc, argv, 0, 1);
        rc |= runChatStoreTests(argc, argv);
        rc |= runChatSearchTests(argc, argv);
        rc |= runChatSidebarTests(argc, argv);
        rc |= runChatUnreadTests(argc, argv);
        rc |= runChatNetworkTests(argc, argv);
        rc |= runChatControllerTests(argc, argv);
        rc |= runChatShellTests(argc, argv);
        rc |= runChatComposerTests(argc, argv);
        rc |= runChatReactionsTests(argc, argv);
        return rc;
    }
    int rc = 0;
    if (0 % shards == shard) rc |= runChatMessagesTests(argc, argv, 0, 2);
    if (1 % shards == shard) rc |= runChatMessagesTests(argc, argv, 1, 2);
    if (2 % shards == shard) rc |= runChatRenderTests(argc, argv, 0, 2);
    if (3 % shards == shard) rc |= runChatRenderTests(argc, argv, 1, 2);
    if (4 % shards == shard) rc |= runChatComposerTests(argc, argv);
    if (5 % shards == shard) {
        rc |= runChatSidebarTests(argc, argv);
        rc |= runChatStoreTests(argc, argv);
        rc |= runChatNetworkTests(argc, argv);
    }
    if (6 % shards == shard) {
        rc |= runChatReactionsTests(argc, argv);
        rc |= runChatUnreadTests(argc, argv);
    }
    if (7 % shards == shard) {
        rc |= runChatShellTests(argc, argv);
        rc |= runChatSearchTests(argc, argv);
        rc |= runChatControllerTests(argc, argv);
    }
    return rc;
}
