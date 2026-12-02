#include "test_system_support.h"

int runUiTests(int argc, char** argv);
int runChatTests(int argc, char** argv);
int runDataTests(int argc, char** argv);
int runCallTests(int argc, char** argv);
int runPlatformTests(int argc, char** argv);

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    int rc = 0;
    rc |= runUiTests(argc, argv);
    rc |= runChatTests(argc, argv);
    rc |= runDataTests(argc, argv);
    rc |= runCallTests(argc, argv);
    rc |= runPlatformTests(argc, argv);
    return rc;
}
