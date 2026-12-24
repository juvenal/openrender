// Spec 067 (tasks T023): the test driver of the machine interface tests. It starts one program, reads the program's JSON Lines stream while the
// program runs, and acts on a named event the moment its line arrives (it sends a signal to the child or to the child's process group, or closes
// its end of the stream) instead of after a sleep. The signal, cancellation and stream tests of this spec use it; MachineInterface_DriverSelfTest
// pins its own behaviour.
//
// What the driver promises:
//   - the child is the leader of a process group of its own (setpgid), so a signal sent to the group reaches the child's descendants and never
//     the test or ctest, whose group is not touched; signalGroup refuses to signal a group that is the driver's own;
//   - SIGINT, SIGTERM and SIGPIPE are default in the child and not blocked, whatever the test process ignores or blocks (a job started in the
//     background by a shell ignores SIGINT);
//   - the child has a time limit of its own: at the limit the driver kills the child's group with SIGKILL, reaps the child and reports timedOut;
//   - the driver signals only its own child and the child's own group, and never a process it did not start;
//   - the stream is the child's standard output, a descriptor number (the child gets a pipe on that descriptor and its standard output is kept
//     apart in stdoutText), or a file the driver creates and truncates before the child starts and reads while the child runs; standard error is
//     always captured; the exit status or the terminating signal is reported.
//
// It uses POSIX calls only (fork, execve, poll, waitpid) and the standard library, and has no process-wide state.
#ifndef MI_DRIVER_H
#define MI_DRIVER_H

#include <functional>
#include <string>
#include <vector>

#include <sys/types.h>

namespace mi {

    struct SDriverOptions {
            enum class EStream { Stdout,
                                 Fd,
                                 Path };

            std::vector<std::string> argv; // argv[0] is the program: a path, or a name found through PATH
            std::vector<std::string> env;  // "NAME=value" entries added to (or replacing the same name in) the driver's environment
            std::string workDir;           // empty: the driver's working directory
            EStream stream = EStream::Stdout;
            int streamFd = 3;       // EStream::Fd: the descriptor the child writes the stream to
            std::string streamPath; // EStream::Path: the file the child writes the stream to
            double timeLimit = 30;  // seconds
            bool stdinPipe = false; // the child's standard input is a pipe the test writes with writeStdin and ends with closeStdin (default: inherited)
    };

    struct SDriverResult {
            bool started = false;  // the program was executed
            bool timedOut = false; // the driver's time limit ended the child
            bool exited = false;   // the child ended by exit(); status holds the status
            int status = -1;
            int signal = 0; // the signal that ended the child, when it did not exit
            std::vector<std::string> lines;
            std::string stderrText;
            std::string stdoutText; // with EStream::Stdout the stream itself, which is read as lines: this stays empty
            double seconds = 0;
    };

    class CDriver {
        public:
            explicit CDriver(SDriverOptions options);
            ~CDriver();
            CDriver(const CDriver &) = delete;
            CDriver &operator=(const CDriver &) = delete;

            using LineCallback = std::function<void(CDriver &, const std::string &)>;
            using EventCallback = std::function<void(CDriver &)>;

            // Called for every line of the stream, in order
            void onLine(LineCallback callback);
            // Called for every line of the stream whose "type" member is `type`, after the onLine callbacks of that line
            void onEvent(const std::string &type, EventCallback callback);
            // Called after every pass of the driver's loop (every 20 ms at most, and whenever the child wrote something) while the child runs: a test
            // looks at a file, a counter or the clock there and acts. This is how a test that has no stream event yet (the stream is phase 8)
            // waits for "a frame is in progress" without a sleep of its own: the fixture display creates a file at its first tile
            void onTick(EventCallback callback);

            // Runs the child to its end (or to the time limit) and returns what happened. Callable once.
            SDriverResult run();

            // Valid from the first callback on (and after run): 0 before the child started
            pid_t childPid() const { return child; }
            // The child's process group as the system reports it (the child's own pid, when the driver made the group), or 0 when there is none
            pid_t groupId() const;

            // Signals the child (never a child that was reaped)
            void signalChild(int sig);
            // Signals the child's process group; refused (nothing is sent) when the group is the driver's own or does not exist
            void signalGroup(int sig);
            // Closes the driver's end of the stream: the child's next write meets a closed pipe (SIGPIPE, if it is default)
            void closeReader();
            // With SDriverOptions::stdinPipe: writes `text` to the child's standard input, and closes that input (end of file for the child). The
            // writing process should ignore SIGPIPE (a write to a child that has ended must not end the test); both do nothing without the pipe
            void writeStdin(const std::string &text);
            void closeStdin();

        private:
            struct SEvent {
                    std::string type;
                    EventCallback callback;
            };

            void feed(std::string &pending, const char *data, size_t size, bool stream);
            void deliver(const std::string &line);
            void drain(int fd, std::string &into);

            SDriverOptions opts;
            std::vector<LineCallback> lineCallbacks;
            std::vector<SEvent> events;
            std::vector<EventCallback> tickCallbacks;
            SDriverResult result;
            pid_t child = 0;
            pid_t group = 0;
            bool reaped = false;
            bool ran = false;
            int streamReadFd = -1; // the read end of the stream pipe, or -1
            int streamFileFd = -1; // EStream::Path: the file being read
            int stdinWriteFd = -1; // SDriverOptions::stdinPipe: the write end of the child's standard input, or -1
            std::string streamPending;
    };

} // namespace mi

#endif
