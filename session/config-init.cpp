// Private startup adapter using the public KConfig API. No library replacement.
#include <KConfig>
#include <QString>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <cstdio>
__attribute__((constructor)) static void configureUnityShell()
{
    const char *request = std::getenv("UNITYPLASMA_CONFIG_INIT");
    if (!request || std::strcmp(request, "1") != 0)
        return;
    char executable[4096];
    const auto size = readlink("/proc/self/exe", executable, sizeof(executable)-1);
    if (size <= 0)
        _exit(125);
    executable[size] = '\0';
    if (std::strcmp(executable, "/usr/bin/plasmashell") != 0)
        _exit(125);
    // Do not propagate loader controls to apps launched by the shell.
    unsetenv("LD_PRELOAD");
    unsetenv("UNITYPLASMA_CONFIG_INIT");
    KConfig::setMainConfigName(QStringLiteral("unityplasma-shellrc"));
    std::fputs("UNITY_CONFIG_NAMESPACE_INITIALIZED\n", stderr);
}
