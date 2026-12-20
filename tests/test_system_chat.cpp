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

int runChatTests(int argc, char** argv) {
    int rc = 0;
    rc |= runChatStoreTests(argc, argv);
    rc |= runChatSearchTests(argc, argv);
    rc |= runChatShellTests(argc, argv);
    rc |= runChatRenderTests(argc, argv);
    rc |= runChatSidebarTests(argc, argv);
    rc |= runChatUnreadTests(argc, argv);
    rc |= runChatMessagesTests(argc, argv);
    rc |= runChatNetworkTests(argc, argv);
    rc |= runChatComposerTests(argc, argv);
    rc |= runChatControllerTests(argc, argv);
    rc |= runChatReactionsTests(argc, argv);
    return rc;
}
