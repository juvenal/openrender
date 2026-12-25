/**
 * Project: openRender
 *
 * File: orender.cpp
 *
 * Description:
 *   This file implements the functionality for orender.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	orender.cpp
//  Classes				:	-
//  Description			:	rib parser
//
////////////////////////////////////////////////////////////////////////
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#include "cancelSignals.h"
#include "capabilities.h"
#include "capabilityReport.h"
#include "common/cancel.h"
#include "common/containers.h"
#include "common/global.h"
#include "common/os.h"
#include "exitStatus.h"
#include "logging.hpp"
#include "ri/parse/ri.h"
#include "ri/parse/rib.h"

#ifdef _WINDOWS
#include <io.h>
#include <process.h>
#else
#include <netinet/tcp.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#define BUFFERSIZE 1024
#define DEFAULT_DAEMON_PORT 24666
#define MAX_LOCALSERVERS 8

// Whether non Windows implementations should exec after fork
// Windows doesn't have / use fork anyway

#define USE_PURE_FORK 0

// Prototype for main
int main(int argc, char *argv[]);
static int gargc;
static char **gargv;
static int isDaemon;
static int silent;
static int noRestart;
static SOCKET listenSock;
static int numLocalServers;
static SOCKET localServerSockets[MAX_LOCALSERVERS];
#ifndef _WINDOWS
static pid_t localServerPids[MAX_LOCALSERVERS]; // the -P:N children, kept to end them after a cancelled render (spec 067, R18)
static int numLocalPids;
#endif

// Stats signal handling
extern "C" {
void printStatsHandler(int);
}

///////////////////////////////////////////////////////////////////////
// Function				:	exitFunction
// Description			:	This function is called before exitting so that if
//							we're running a server, it can spawn another one
// Return Value			:	-
// Comments				:
void exitFunction() {
    if (isDaemon == TRUE) {
        // Close socket before respawning
        closesocket(listenSock);

        if (noRestart == FALSE) {
            char **argv = new char *[gargc + 2];
            int i;

            for (i = 0; i < gargc; ++i)
                argv[i] = gargv[i];
            argv[i++] = (char *)"-q";
            argv[i] = NULL;

            // use execvp to search PATH, incase openrender
            // isn't on the default search path
#ifdef _WINDOWS
            _execvp(argv[0], argv);
#else
            execvp(argv[0], argv);
#endif
            delete[] argv;
        }
    }
    else if (numLocalServers > 0) {
        // we have open local sockets, close them
        (void)closesocket(listenSock);
        for (int j = 0; j < numLocalServers; j++) {
            (void)closesocket(localServerSockets[j]);
        }
        // we may wish to kill subprocesses here
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	printVersion
// Description			:	Print the version
// Return Value			:	-
// Comments				:
void printVersion() {
    printf("orender - A RenderMan CLI Renderer\n");
    printf(OPENRENDER_PROJECT_NAME " - Open Rendering Tools %s (Adheres to the RenderMan Standard)\n", openrender_version_string());
    printf("   (c) Copyright 2025-2026 by Juvenal A. Silva Jr.  All rights reserved.\n\n");
    printf("       The RenderMan (R) Interface Procedures and RIB Protocol are:\n");
    printf("            Copyright 1988, 1989, Pixar. All rights reserved.\n");
    printf("            RenderMan (R) is a registered trademark of Pixar\n");
}

///////////////////////////////////////////////////////////////////////
// Function				:	orenderExit
// Description			:	End the process with a status of exitStatus.h; the one place orender leaves through exit() (spec 067)
// Return Value			:	-
// Comments				:
static void orenderExit(int status) {
    exit(status);
}

///////////////////////////////////////////////////////////////////////
// Function				:	printUsage
// Description			:	Print the stinking usage
// Return Value			:	-
// Comments				:
void printUsage() {
    printf("Usage: orender [options] file.rib [file.rib ...]\n");
    printf("Listing several RIB files concatenates them before rendering.\n\n");
    printf("  Options:\n");
    printf("    -f <range>      Render only a subsequence of frames:\n");
    printf("                      -f 43     = Render only the 43rd frame\n");
    printf("                      -f 5:15   = Render frames 5 thru 15\n");
    printf("                      -f 5:2:15 = Render every second frame from 5 thru 15\n");
    printf("    -q              Quiet mode; errors and warnings are ignored\n");
    printf("    -d              Ignore the display drivers and use framebuffer\n");
    printf("    -t              Print renderer statistics after every frame\n");
    printf("    -p              Display rendering progress\n");
    printf("    -P:<n>          Render using <n> processes; default is using one process\n");
    printf("    -t:<n>          Render using <n> threads; default is one thread per CPU core\n");
    printf("    -r [port]       Start a network server. If given, use port <port>\n");
    printf("    -k <serverlist> Stop network servers in <serverlist>\n");
    printf("    -s <serverlist> Render on network servers in <serverlist>\n");
    printf("                    <serverlist> specified as <IP[:port],IP[:port],...>\n");
    printf("    -v              Display version information\n");
    printf("    -x <level>      Set log level: 1=ERROR, 2=WARN, 3=INFO, 4=DEBUG (default: NONE)\n");
    printf("    --capabilities  Print what this build can do; with --json, as JSON\n");
    printf("    -h              Display this help\n\n");
    printf("Exit status:\n");
#define OR_EXIT_STATUS_HELP(name, number, meaning) printf("  %5d  %-12s %s\n", (int)(number), #name, meaning);
    OR_EXIT_STATUS_TABLE(OR_EXIT_STATUS_HELP)
#undef OR_EXIT_STATUS_HELP
    printf("\n");
    printf("Environment variables:\n");
    printf("  ORENDERHOME      " OPENRENDER_PROJECT_NAME " installation root path\n");
    printf("  SHADERS          Shader search path\n");
}

///////////////////////////////////////////////////////////////////////
// Function				:	riThread
// Description			:	The main rendering thread
// Return Value			:
// Comments				:
void riThread(void *w) {
    T64 *buffer = (T64 *)w;
    char managerString[1024];
    T64 a;

    // Extract SOCKET from pointer storage (64-bit safe)
    SOCKET peer_socket = static_cast<SOCKET>(reinterpret_cast<uintptr_t>(buffer[0].pointer));

    a.integer = 0;
    send(peer_socket, (char *)&a, sizeof(T64), 0);

    snprintf(managerString, sizeof(managerString), "#rib:%s net:client=%zu", buffer[1].string,
             static_cast<size_t>(reinterpret_cast<uintptr_t>(buffer[0].pointer)));

    // I may want to do this in a seperate process
    RiBegin(managerString);

#ifndef _WINDOWS
    signal(SIGHUP, printStatsHandler);
#ifdef SIGINFO
    signal(SIGINFO, printStatsHandler);
#endif
#endif

    char *source = strdup(buffer[1].string);
    char *pstart = source;
    char *pend;
    do {
        pend = strchr(pstart, ':');
        if (pend)
            *pend = '\0';
        RiReadArchive(pstart, NULL, NULL);
        pstart = pend + 1;
    } while (pend);
    free(source);
    RiEnd();
}

///////////////////////////////////////////////////////////////////////
// Function				:	rndrc
// Description			:	run as a local server and connect to client
// Return Value			:	-
// Comments				:	Servers connect back to client to avoid race
void rndrc(char *ribFile, int port) {
    char managerString[1024];
    SOCKET sock;
    struct sockaddr_in client;

#ifdef _WINDOWS
    WSADATA wsaData;

    // Init the winsock
    if (WSAStartup(0x202, &wsaData) == SOCKET_ERROR) {
        WSACleanup();
        if (silent == FALSE)
            fprintf(stderr, "Winsock init error\n");
        return;
    }
#else
// For platforms where we can't disable sigpipe per socket, do it globally
#ifndef SO_NOSIGPIPE
    signal(SIGPIPE, SIG_IGN);
#endif
#endif

    unsigned int attemptAddress = INADDR_ANY;

    // Here we include robustness for Windows not allowing bind / connect to ANY
retryBind:

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        if (silent == FALSE)
            fprintf(stderr, "Socket error\n");
        return;
    }

    // Ensure there's no delay on network transactions
    int val = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&val, sizeof(int));
    val = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&val, sizeof(int));

    // connect to server

    client.sin_family = AF_INET;
    client.sin_addr.s_addr = htonl(attemptAddress);
    client.sin_port = htons(port);

    if (connect(sock, (struct sockaddr *)&client, sizeof(client)) < 0) {
        // Retry with loopback
        if (attemptAddress != INADDR_LOOPBACK) {
            closesocket(sock);
            attemptAddress = INADDR_LOOPBACK;
            goto retryBind;
        }
        if (silent == FALSE)
            fprintf(stderr, "Connection error\n");
        closesocket(sock);
        return;
    }

    // Run the rib

    snprintf(managerString, sizeof(managerString), "#rib:%s net:locclient=%d", ribFile, sock);

    RiBegin(managerString);

#ifndef _WINDOWS
    signal(SIGHUP, printStatsHandler);
#ifdef SIGINFO
    signal(SIGINFO, printStatsHandler);
#endif
#endif

    char *source = strdup(ribFile);
    char *pstart = source;
    char *pend;
    do {
        pend = strchr(pstart, ':');
        if (pend)
            *pend = '\0';
        RiReadArchive(pstart, NULL, NULL);
        pstart = pend + 1;
    } while (pend);
    free(source);
    RiEnd();
}

///////////////////////////////////////////////////////////////////////
// Function				:	runLocalServers
// Description			:	Run a set of subprocess and pre-accept connects
// Return Value			:	-
// Comments				:	the accepted sockets are handed back in managerString
int runLocalServers(int numChildren, char *ribFile, char *managerString) {
    SOCKET sock;
    struct sockaddr_in me;
    int listenPort;
    char *tmp = managerString + strlen(managerString);
    int i;

#ifdef _WINDOWS
    WSADATA wsaData;

    // Init the winsock
    if (WSAStartup(0x202, &wsaData) == SOCKET_ERROR) {
        WSACleanup();
        if (silent == FALSE)
            fprintf(stderr, "Winsock init error\n");
        return FALSE;
    }
#else
// For platforms where we can't disable sigpipe per socket, do it globally
#ifndef SO_NOSIGPIPE
    signal(SIGPIPE, SIG_IGN);
#endif
#endif

    // Create the socket
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        if (silent == FALSE)
            fprintf(stderr, "Socket error\n");
        return FALSE;
    }

    // Ensure there's no delay on network transactions
    int val = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&val, sizeof(int));
    val = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&val, sizeof(int));

    // Bind to a port (let the os decide which)
    me.sin_family = AF_INET;
    me.sin_addr.s_addr = htonl(INADDR_ANY);
    me.sin_port = htons(0);
    if (bind(sock, (struct sockaddr *)&me, sizeof(me)) < 0) {
        if (silent == FALSE)
            fprintf(stderr, "Bind error\n");
        (void)closesocket(sock);
        return FALSE;
    }

    // work out which port we bound to
    socklen_t namelen = sizeof(me);
    if (getsockname(sock, (struct sockaddr *)&me, &namelen) < 0) {
        fprintf(stderr, "Could not determine port for bound socket\n");
        (void)closesocket(sock);
        return FALSE;
    }
    listenPort = ntohs(me.sin_port);

    // Save socket so we can close it on fatal errors
    listenSock = sock;

    // Listen to incoming connections
    if (listen(sock, SOMAXCONN) < 0) {
        if (silent == FALSE)
            fprintf(stderr, "Socket error\n");
        (void)closesocket(sock);
        return FALSE;
    }

    // fork or launch the children
    {
        char portbuf[20];

        // prepare the args for child process
        snprintf(portbuf, sizeof(portbuf), "%d", listenPort);

        // The command line arguments
        char *const argv[] = {gargv[0], (char *)"-q", (char *)"-c", portbuf, ribFile, NULL};

        for (int k = 0; k < numChildren; k++) {
#ifdef _WINDOWS
            // use _spawnvp to search PATH, incase openrender
            // isn't on the default search path
            intptr_t pid = _spawnvp(_P_NOWAIT, argv[0], argv);
            if (pid <= 0) {
                if (silent == FALSE)
                    fprintf(stderr, "Failed to launch subprocess\n");
                return FALSE;
            }
#else
            long pid = fork();
            if (pid < 0) {
                // We failed to fork
                if (silent == FALSE)
                    fprintf(stderr, "Failed to launch subprocess\n");
                return FALSE;
            }
            else if (pid == 0) {
// We are now the child server
#if USE_PURE_FORK
                // We can actually skip the exec alltogether
                // which is useful if true local sockets were used
                rndrc(ribFile, listenPort);
                orenderExit(kExit_success);
#else
                // use execvp to search PATH, incase openrender
                // isn't on the default search path
                execvp(argv[0], argv);
                orenderExit(kExit_success);
#endif
            }
            if (numLocalPids < MAX_LOCALSERVERS)
                localServerPids[numLocalPids++] = (pid_t)pid;
#endif
        }
    }

    // pre-accept the local servers

    strcpy(tmp, "locservers=");
    tmp += strlen(tmp);

    // accept the connections
    for (i = 0; i < numChildren; i++) {
        SOCKET peer;
        socklen_t servLen = sizeof(sockaddr_in);
        sockaddr_in serv;
        fd_set fds;
        timeval timeout;

        // implement a timeout for sockets (so we don't wait for ever for subprocesses)
        FD_ZERO(&fds);
        FD_SET(sock, &fds);
        timeout.tv_sec = 4;
        timeout.tv_usec = 0;
        if (select((int)sock + 1, &fds, NULL, NULL, &timeout) <= 0) {
            if (silent == FALSE)
                fprintf(stderr, "Timeout waiting for socket\n");
            (void)closesocket(sock);
            return FALSE;
        }

        // finally if we didn't time out, accept the connection
        peer = accept(sock, (sockaddr *)&serv, &servLen);

#ifdef SO_NOSIGPIPE
        val = 1;
        setsockopt(peer, SOL_SOCKET, SO_NOSIGPIPE, (const char *)&val, sizeof(int));
#endif

        if (peer != INVALID_SOCKET) {
            // record peer socket
            localServerSockets[numLocalServers++] = peer;

            if (i < numChildren - 1)
                snprintf(tmp, sizeof(managerString) - (tmp - managerString), "%d,", peer);
            else
                snprintf(tmp, sizeof(managerString) - (tmp - managerString), "%d", peer);
            tmp += strlen(tmp);
        }
        else {
            if (silent == FALSE)
                fprintf(stderr, "Socket error\n");
            (void)closesocket(sock);
            return FALSE;
        }
    }

    // Close socket before exiting
    (void)closesocket(sock);

    return TRUE;
}

///////////////////////////////////////////////////////////////////////
// Function				:	endLocalServers
// Description			:	End the -P:N children of a render that was cancelled (spec 067, R18)
// Return Value			:	-
// Comments				:	A child reads the whole RIB itself, so after the cancelled frame it would go on to the next one. It ignores the
//							signals of the terminal (rndrc's caller), so the parent is the one that ends it: SIGKILL, then wait. The framebuffer
//							display sets SIGCHLD to ignored, in which case waitpid answers ECHILD, and that counts as done.
static void endLocalServers() {
#ifndef _WINDOWS
    for (int i = 0; i < numLocalPids; i++)
        kill(localServerPids[i], SIGKILL);
    for (int i = 0; i < numLocalPids; i++) {
        int status;
        while (waitpid(localServerPids[i], &status, 0) < 0 && errno == EINTR) {
        }
    }
    numLocalPids = 0;
#endif
}

///////////////////////////////////////////////////////////////////////
// Function				:	rndrd
// Description			:	Run the network daemon
// Return Value			:	-
// Comments				:
void rndrd(int port) {
    SOCKET sock;
    struct sockaddr_in me;
    T64 buffer[BUFFERSIZE]; // Changed to T64 to support 64-bit SOCKET values
    int running = TRUE;

#ifdef _WINDOWS
    WSADATA wsaData;

    // Init the winsock
    if (WSAStartup(0x202, &wsaData) == SOCKET_ERROR) {
        WSACleanup();
        if (silent == FALSE)
            fprintf(stderr, "Winsock init error\n");
    }
#else
// For platforms where we can't disable sigpipe per socket, do it globally
#ifndef SO_NOSIGPIPE
    signal(SIGPIPE, SIG_IGN);
#endif
#endif

    // Create the socket
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        if (silent == FALSE)
            fprintf(stderr, "Socket error\n");
        return;
    }

    // Ensure there's no delay on network transactions
    int val = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&val, sizeof(int));
    val = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&val, sizeof(int));

    // Bind to the port
    me.sin_family = AF_INET;
    me.sin_addr.s_addr = htonl(INADDR_ANY);
    me.sin_port = htons(port);
    if (bind(sock, (struct sockaddr *)&me, sizeof(me)) < 0) {
        if (silent == FALSE)
            fprintf(stderr, "Bind error\n");
        return;
    }

    // Display the information
    {
        char hostName[128];
        hostent *hostinfo;

        if (gethostname(hostName, sizeof(hostName)) == 0) {
            if ((hostinfo = gethostbyname(hostName)) != NULL) {
                if (silent == FALSE) {
                    printf("Active at %s:%d\n", inet_ntoa(*(struct in_addr *)*hostinfo->h_addr_list), ntohs(me.sin_port));
                    fflush(stdout);
                }
            }
        }
    }

    // We're running a daemon
    isDaemon = TRUE;

    // Save socket so we can close it on fatal errors
    listenSock = sock;

    // Listen to incoming connections
    listen(sock, SOMAXCONN);
    while (running == TRUE) {
        SOCKET peer;
        socklen_t servLen = sizeof(sockaddr_in);
        sockaddr_in serv;

        peer = accept(sock, (sockaddr *)&serv, &servLen);

        if (peer != INVALID_SOCKET) {

// If supported / needed, disable sigpipe (needs to be an connected socket)
#ifdef SO_NOSIGPIPE
            val = 1;
            setsockopt(peer, SOL_SOCKET, SO_NOSIGPIPE, (const char *)&val, sizeof(int));
#endif

            // Handle the message
            recv(peer, (char *)&buffer[1], (BUFFERSIZE - 1) * sizeof(T64), 0);
            if (strncmp((char *)&buffer[1], " quit", 5) == 0) {
                noRestart = TRUE;
                running = FALSE;
            }
            else {
                // Store SOCKET in pointer-sized storage (safe for both 32-bit and 64-bit)
                static_assert(sizeof(SOCKET) <= sizeof(void *),
                              "SOCKET must fit in pointer-sized storage");
                buffer[0].pointer = reinterpret_cast<void *>(static_cast<uintptr_t>(peer));

                riThread((void *)buffer);

                running = TRUE;
            }

            // Close peer socket
            closesocket(peer);
        }
    }

    // Close socket before exiting
    closesocket(sock);
}

///////////////////////////////////////////////////////////////////////
// Function				:	printCapabilities
// Description			:	--capabilities: collect what this build can do and print it, as text or (json) as one JSON line. Needs no scene and starts no renderer.
//							A display module runs its initialisers while it is loaded, and what it prints on stdout goes to stderr (D12): the report on
//							stdout stays the only thing there. No signal handler is installed (D3).
// Return Value			:	-
// Comments				:	The caller exits 0. A directory of the display path that cannot be read is named on stderr, once, unless -q (D13).
static void printCapabilities(int json, int quiet) {
    SCapabilities capabilities;

    fflush(stdout);
    const int savedStdout = dup(1);
    if (savedStdout < 0 || dup2(2, 1) < 0) {
        fprintf(stderr, "Cannot keep the module output off stdout\n");
        orenderExit(kExit_usage);
    }
    capabilities = collectCapabilities();
    fflush(stdout);
    dup2(savedStdout, 1);
    close(savedStdout);

    if (quiet == FALSE) {
        for (const std::string &directory : capabilities.unreadableDirectories)
            fprintf(stderr, "Cannot read the display directory '%s', it is skipped\n", directory.c_str());
    }

    const std::string report = json ? capabilityReportJson(capabilities) + "\n" : capabilityReportText(capabilities);
    fwrite(report.data(), 1, report.size(), stdout);
    fflush(stdout);
}

///////////////////////////////////////////////////////////////////////
// Function				:	main
// Description			:	The god
// Return Value			:	-
// Comments				:
int main(int argc, char *argv[]) {
    int i;
    char managerString[1024];
    char managerString2[2048];
    int server = FALSE;
    int client = FALSE;
    int localserver = FALSE;
    int killservers = FALSE;
    char *source = NULL;
    int port = 0;
    int clientport = 0;
    const char *frameRange = NULL;
    int frameBufferOnly = FALSE;
    int displayStats = FALSE;
    int displayProgress = FALSE;
    int logLevelArg = 0;
    int numThreads = -1;
    int localChildren = 0;
    int capabilities = FALSE;
    int jsonOutput = FALSE;

    // Enable memory leak detection/report
#ifdef _WINDOWS
#ifdef _DEBUG
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif
#endif

    // Default log level is NONE (no application-level logging unless requested)
    set_log_level(LogLevel::NONE);

    // Register the exit stuff
    managerString[0] = '\0';
    gargc = argc;
    gargv = argv;
    isDaemon = FALSE;
    silent = FALSE;
    numLocalServers = 0;
    atexit(exitFunction);

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "-help") == 0 || strcmp(argv[i], "--help") == 0) {
            printVersion();
            printf("\n");
            printUsage();
            if (source)
                free(source);
            orenderExit(kExit_success);
        }
        else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "-version") == 0 || strcmp(argv[i], "--version") == 0) {
            printVersion();
            if (source)
                free(source);
            orenderExit(kExit_success);
        }
        else if (strcmp(argv[i], "-r") == 0) {
            i++;

            if ((i < argc) && (sscanf(argv[i], "%d", &port) == 1)) {
            }
            else {
                port = DEFAULT_DAEMON_PORT;
                i--;
            }
        }
        else if (strcmp(argv[i], "-q") == 0) {
            silent = TRUE;
        }
        else if (strcmp(argv[i], "-x") == 0) {
            if (++i < argc) {
                logLevelArg = atoi(argv[i]);
            }
        }
        else if (strcmp(argv[i], "-c") == 0) {
            client = TRUE;

            i++;
            if (i >= argc) {
                if (silent == FALSE)
                    fprintf(stderr, "Was expecting client port\n");
                orenderExit(kExit_usage);
            }

            if (sscanf(argv[i], "%d", &clientport) != 1) {
                if (silent == FALSE)
                    fprintf(stderr, "Unrecognized client port\n");
                orenderExit(kExit_usage);
            }
        }
        else if (strcmp(argv[i], "--capabilities") == 0) {
            capabilities = TRUE;
        }
        else if (strcmp(argv[i], "--json") == 0) {
            jsonOutput = TRUE;
        }
        else if (strcmp(argv[i], "-sizereport") == 0) {
            printf("Size Report:\n");
            printf("        sizeof(char): %zu\n", sizeof(char));
            printf("       sizeof(short): %zu\n", sizeof(short));
            printf("         sizeof(int): %zu\n", sizeof(int));
            printf("        sizeof(long): %zu\n", sizeof(long));
            printf("   sizeof(long long): %zu\n", sizeof(long long));
            printf("      sizeof(void *): %zu\n", sizeof(void *));
            printf("         sizeof(T32): %zu\n", sizeof(T32));
            printf("         sizeof(T64): %zu\n", sizeof(T64));
            printf("      sizeof(TMutex): %zu\n", sizeof(TMutex));
            orenderExit(kExit_success);
        }
        else if (strcmp(argv[i], "-s") == 0) {
            server = TRUE;

            i++;
            if (i >= argc) {
                if (silent == FALSE)
                    fprintf(stderr, "Was expecting list of servers\n");
                orenderExit(kExit_usage);
            }
            snprintf(managerString, sizeof(managerString), "servers=%s", argv[i]);
        }
        else if (strcmp(argv[i], "-k") == 0) {
            server = TRUE;
            killservers = TRUE;

            i++;
            if (i >= argc) {
                if (silent == FALSE)
                    fprintf(stderr, "Was expecting list of servers\n");
                orenderExit(kExit_usage);
            }
            snprintf(managerString, sizeof(managerString), "killservers=%s", argv[i]);
        }
        else if (strcmp(argv[i], "-f") == 0) {
            i++;
            if (i >= argc) {
                if (silent == FALSE)
                    fprintf(stderr, "Was expecting the frame range\n");
                orenderExit(kExit_usage);
            }

            frameRange = argv[i];
        }
        else if (strncmp(argv[i], "-P:", 3) == 0) {
            localChildren = atoi(argv[i] + 3);
            localserver = TRUE;

            if (localChildren > MAX_LOCALSERVERS) {

                if (silent == FALSE)
                    fprintf(stderr, "Cannot run more than %d local processes\n", MAX_LOCALSERVERS);
                localChildren = MAX_LOCALSERVERS;
            }
        }
        else if (strcmp(argv[i], "-d") == 0) {
            frameBufferOnly = TRUE;
        }
        else if (strncmp(argv[i], "-t:", 3) == 0) {
            numThreads = atoi(argv[i] + 3);
        }
        else if (strcmp(argv[i], "-t") == 0) {
            displayStats = TRUE;
        }
        else if (strcmp(argv[i], "-p") == 0) {
            displayProgress = TRUE;
        }
        else if (argv[i][0] == '-' && argv[i][1] != 0) {
            // Starts with '-' but not matched any option
            if (silent == FALSE)
                fprintf(stderr, "Unknown option '%s'\n", argv[i]);
        }
        else {
            // Create colon-separated list of source RIBs
            if (!source) {
                source = strdup(argv[i]);
            }
            else {
                char *tmp = (char *)malloc(strlen(source) + 1 + strlen(argv[i]) + 1);
                strcpy(tmp, source);
                strcat(tmp, ":");
                strcat(tmp, argv[i]);
                free(source);
                source = tmp;
            }
        }
    }

    // Errors of the two options (spec 067): status 1 and one line on stderr, also with -q, before anything is read or rendered
    if (capabilities == TRUE && source != NULL) {
        fprintf(stderr, "--capabilities does not take a scene file\n");
        free(source);
        orenderExit(kExit_usage);
    }
    if (jsonOutput == TRUE && capabilities != TRUE) {
        fprintf(stderr, "--json is only used with --capabilities\n");
        if (source)
            free(source);
        orenderExit(kExit_usage);
    }

    // --capabilities: the report, with no scene read, no renderer started and no signal handler (spec 067)
    if (capabilities == TRUE) {
        printCapabilities(jsonOutput, silent);
        if (source)
            free(source);
        orenderExit(kExit_success);
    }

    // Read from STDIN if no source given
    if (source == NULL)
        source = strdup("-");

    // Validate option combinations
    if ((client | server | localserver) && (client ^ server ^ localserver) == 0) {
        fprintf(stderr, "Invalid combination of client and server options\n");
        free(source);
        orenderExit(kExit_usage);
    }

    // FIXME: remove once multithreaded netrenders are working
    if ((client | server | localserver) && numThreads > 0) {
        fprintf(stderr, "Using threads is currently not possible for network or multiprocess renders; turning off threads.\n");
        numThreads = 0;
    }

    // Apply log level selection if requested (-x).
    // Also export ORENDER_LOG_LEVEL so DSO plugins (framebuffer.so) and
    // spawned subprocesses (orender-fb-macos) can sync to the same level.
    if (logLevelArg == 1) {
        set_log_level(LogLevel::ERROR);
        setenv("ORENDER_LOG_LEVEL", "1", 1);
    }
    else if (logLevelArg == 2) {
        set_log_level(LogLevel::WARN);
        setenv("ORENDER_LOG_LEVEL", "2", 1);
    }
    else if (logLevelArg == 3) {
        set_log_level(LogLevel::INFO);
        setenv("ORENDER_LOG_LEVEL", "3", 1);
    }
    else if (logLevelArg == 4) {
        set_log_level(LogLevel::DEBUG);
        setenv("ORENDER_LOG_LEVEL", "4", 1);
    }

    // Launch into daemon mode if appropriate
    if (port != 0) {
        if ((localChildren != 0) | server) {
            fprintf(stderr, "Using multiple processes is not possible for network renders\n");
            free(source);
            orenderExit(kExit_usage);
        }

        noRestart = FALSE;
        rndrd(port);
        free(source);
        orenderExit(kExit_success);
    }

    // Deal with stdin renders
    if (strcmp(source, "-") == 0) {
        if ((client | server | localserver) && (silent == FALSE) && (killservers != TRUE)) {
            fprintf(stderr, "Using STDIN pipe is not possible for network or multiprocess renders\n");
            free(source);
            orenderExit(kExit_usage);
        }
    }

    // From here the render is under way: SIGINT and SIGTERM stop it (spec 067, D3). Not for a -c child (its parent ends it; its branch comes
    // after runLocalServers below) and not for -k (it renders nothing). Installed before the subprocesses start and before RiBegin, so a signal
    // that comes while they start is kept and acted on when start-up has ended.
    if (clientport == 0 && killservers != TRUE) {
        installCancelHandlers();
    }

    // Launch local servers if needed
    if (localChildren != 0) {
        noRestart = TRUE;

        // verify RIBs exists
        char *pstart = source;
        char *pend;
        do {
            pend = strchr(pstart, ':');
            if (pend)
                *pend = '\0';
            if (osFileExists(pstart) == FALSE) {
                if (silent == FALSE)
                    fprintf(stderr, "Cannot find RIB file '%s'\n", pstart);
                free(source);
                orenderExit(kExit_usage);
            }
            if (pend)
                *pend = ':';
            pstart = pend + 1;
        } while (pend);

        // run teh servers
        if (runLocalServers(localChildren, source, managerString) == FALSE) {
            if (silent == FALSE)
                fprintf(stderr, "Failed to launch subprocesses\n");
            free(source);
            orenderExit(kExit_usage);
        }
    }

    // Launch as spawned local server if needed
    if (clientport != 0) {
        // A -P:N child (and any -c client): a signal of the terminal reaches the whole process group, and a child that died first would turn
        // the parent's "cancelled" into "Connection broken". The parent ends it (endLocalServers); with no parent, the end of the connection does
#ifndef _WINDOWS
        signal(SIGINT, SIG_IGN);
        signal(SIGTERM, SIG_IGN);
#endif
        rndrc(source, clientport);
        free(source);
        orenderExit(kExit_success);
    }

    // Create the command line for the ri
    if (client | server | localserver) {
        snprintf(managerString2, sizeof(managerString2), "#rib:%s net:%s", source, managerString);
    }
    else {
        snprintf(managerString2, sizeof(managerString2), "#");
    }

    if (frameRange != NULL) {
        strcat(managerString2, " frames:");
        strcat(managerString2, frameRange);
    }

    if (frameBufferOnly) {
        strcat(managerString2, " fbonly:");
    }

    RiBegin(managerString2);

    // Start-up has ended: the parser and the dispatchers now act on a request, one made during start-up included (D3)
    armCancelChecks();

#ifndef _WINDOWS
    signal(SIGHUP, printStatsHandler);
#ifdef SIGINFO
    signal(SIGINFO, printStatsHandler);
#endif
#endif

    if (silent == TRUE)
        RiErrorHandler(RiErrorIgnore);
    if (displayStats == TRUE) {
        RtInt level = 3;
        RiOption(RI_STATISTICS, RI_ENDOFFRAME, &level, RI_NULL);
    }

    if (displayProgress == TRUE) {
        RtInt progress = 1;
        RiOption(RI_STATISTICS, RI_PROGRESS, &progress, RI_NULL);
    }

    if (numThreads > 0) {
        RiOption(RI_LIMITS, RI_NUMTHREADS, &numThreads, RI_NULL);
    }

    if (!killservers) {
        char *pstart = source;
        char *pend;
        do {
            pend = strchr(pstart, ':');
            if (pend)
                *pend = '\0';
            if (!cancelRequested()) { // no later scene file starts once a signal came
                RiReadArchive(pstart, NULL, NULL);
            }
            if (pend)
                *pend = ':';
            pstart = pend + 1;
        } while (pend);
    }

    // The end of the scene input is the moment that decides whether a signal stopped the render (D2, O2): the number is read once, here. A
    // signal after this read does not change the status, because the images are complete.
    const int signalAtEnd = cancelSignal();

    // A parse that was cut short may leave blocks open (a world block, an attribute, a motion, a solid, an object): close them so that
    // every started display is finished
    if (cancelRequested()) {
        riEndOpenBlocks();
    }

    RiEnd();
    free(source);

    // A cancelled render ends its -P:N children (they would otherwise go on to read the next frame)
    if (signalAtEnd != 0 || cancelRequested()) {
        endLocalServers();
    }

    // 128 + the signal when a first signal came before the end of the scene input, else 255 for an error or a severe error, else 0
    return finalExitStatus(signalAtEnd, RiLastError);
}
