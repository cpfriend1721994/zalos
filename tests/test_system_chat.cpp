int runChatStoreTests(int argc, char** argv);
int runChatSearchTests(int argc, char** argv);
int runChatShellTests(int argc, char** argv);
int runChatRenderTests(int argc, char** argv);
int runChatSidebarTests(int argc, char** argv);
int runChatUnreadTests(int argc, char** argv);
int runChatMessagesTests(int argc, char** argv);
int runChatNetworkTests(int argc, char** argv);
int runChatComposerTests(int argc, char** argv);
int runChatControllerTests(int argc, char** argv);
int runChatReactionsTests(int argc, char** argv);

int runChatTests(int argc, char** argv, int shard, int shards) {
    struct Part {
        int (*run)(int, char**);
        int group;
    };
    static constexpr Part parts[] = {
        {runChatRenderTests, 0},
        {runChatMessagesTests, 1},
        {runChatStoreTests, 1},
        {runChatSearchTests, 1},
        {runChatSidebarTests, 1},
        {runChatUnreadTests, 1},
        {runChatNetworkTests, 1},
        {runChatControllerTests, 1},
        {runChatShellTests, 2},
        {runChatComposerTests, 2},
        {runChatReactionsTests, 2},
    };
    int rc = 0;
    for (const Part& part : parts) {
        if (part.group % shards == shard) rc |= part.run(argc, argv);
    }
    return rc;
}
