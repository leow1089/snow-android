/*
 * Runs snow-install as root for the Installer app. Listens on a socket that
 * only the system user can open; the only requests are the three below.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cutils/sockets.h>

static void wake_lock(const char *file)
{
    int fd = open(file, O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return;
    write(fd, "snow_install", 12);
    close(fd);
}

static void serve(int client)
{
    char request[16], buf[512], *option;
    int out[2], status = 0;
    ssize_t n;
    pid_t pid;

    n = read(client, request, sizeof(request) - 1);
    if (n <= 0)
        return;
    request[n] = 0;
    if (!strcmp(request, "check\n"))
        option = "--check";
    else if (!strcmp(request, "erase\n"))
        option = "--yes-erase";
    else if (!strcmp(request, "update\n"))
        option = "--update";
    else
        return;

    if (pipe(out))
        return;
    wake_lock("/sys/power/wake_lock");
    pid = fork();
    if (pid == 0) {
        signal(SIGPIPE, SIG_DFL);
        dup2(out[1], 1);
        dup2(out[1], 2);
        close(out[0]);
        close(out[1]);
        execl("/system/bin/sh", "sh", "/system/bin/snow-install", option, (char *)NULL);
        _exit(127);
    }
    close(out[1]);
    /* read to the end even if the app has gone: the install must finish */
    while ((n = read(out[0], buf, sizeof(buf))) > 0 || (n < 0 && errno == EINTR))
        if (n > 0)
            send(client, buf, n, MSG_NOSIGNAL);
    close(out[0]);
    if (pid > 0)
        waitpid(pid, &status, 0);
    wake_lock("/sys/power/wake_unlock");
    n = snprintf(buf, sizeof(buf), "EXIT %d\n",
                 (pid > 0 && WIFEXITED(status)) ? WEXITSTATUS(status) : 1);
    send(client, buf, n, MSG_NOSIGNAL);
}

int main(void)
{
    int server = android_get_control_socket("snow_install");

    signal(SIGPIPE, SIG_IGN);
    if (server < 0 || listen(server, 2))
        return 1;
    fcntl(server, F_SETFD, FD_CLOEXEC);
    for (;;) {
        struct ucred peer;
        socklen_t len = sizeof(peer);
        int client = accept4(server, NULL, NULL, SOCK_CLOEXEC);

        if (client < 0) {
            sleep(1);
            continue;
        }
        if (!getsockopt(client, SOL_SOCKET, SO_PEERCRED, &peer, &len) &&
                (peer.uid == 1000 || peer.uid == 0))
            serve(client);
        close(client);
    }
}
