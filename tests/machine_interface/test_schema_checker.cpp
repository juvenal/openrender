// Spec 067 (SC-008): MachineInterface_SchemaChecker. The project's schema checker, `mi_schema <schema> <instance>`, implements the subset of
// JSON Schema that contracts/events.md names ("Schema files") and nothing else. This test runs it over the rows of
// schema_fixtures/cases.txt: one accepting and one refusing fixture for each keyword of the subset (type as a name and as a list, required,
// properties, items, enum, const, oneOf next to required and properties of the same object), $schema and title as annotations, an unknown
// keyword (an error, in every place a schema can stand), a missing or empty schema or instance file (an error: a check that reads nothing
// fails, CLAUDE.md gotcha 43), JSON Lines, and an integer written as 1.0, which is not an integer.
//
// Exit status of mi_schema, which the rows pin: 0 valid, 1 not valid, 2 the checker could not decide (bad schema, unknown keyword, an
// unreadable, empty or malformed file, wrong arguments). A refusal row requires 1, never "any non-zero": a checker that fails for another
// reason must not pass as a checker that refuses. A non-zero run also has to say why on stderr.
//
// usage: test_schema_checker <path of mi_schema> <schema_fixtures directory>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

    struct SRow {
            int expected;
            std::string schema;
            std::string instance;
            std::string label;
            int line;
    };

    struct SRun {
            bool started = false;
            bool exited = false;
            int status = -1;
            int signal = 0;
            std::string output; // stdout and stderr, in that order
            std::string error;
    };

    std::vector<SRow> readRows(const std::string &path) {
        std::vector<SRow> rows;
        std::ifstream in(path);
        std::string line;
        int n = 0;
        while (std::getline(in, line)) {
            n++;
            const size_t hash = line.find('#');
            std::string label = hash == std::string::npos ? "" : line.substr(hash + 1);
            while (!label.empty() && label.front() == ' ')
                label.erase(0, 1);
            std::istringstream fields(hash == std::string::npos ? line : line.substr(0, hash));
            SRow row;
            if (!(fields >> row.expected >> row.schema >> row.instance))
                continue;
            row.label = label;
            row.line = n;
            rows.push_back(row);
        }
        return rows;
    }

    // Runs `program args...` with its output captured. The children of the test never read standard input.
    SRun run(const std::string &program, const std::vector<std::string> &args) {
        SRun r;
        int out[2], err[2];
        if (pipe(out) != 0 || pipe(err) != 0) {
            r.error = "pipe failed";
            return r;
        }
        const pid_t pid = fork();
        if (pid < 0) {
            r.error = "fork failed";
            return r;
        }
        if (pid == 0) {
            const int devnull = open("/dev/null", O_RDONLY);
            dup2(devnull, 0);
            dup2(out[1], 1);
            dup2(err[1], 2);
            close(out[0]);
            close(out[1]);
            close(err[0]);
            close(err[1]);
            std::vector<char *> argv;
            argv.push_back(const_cast<char *>(program.c_str()));
            for (const std::string &a : args)
                argv.push_back(const_cast<char *>(a.c_str()));
            argv.push_back(nullptr);
            execv(program.c_str(), argv.data());
            _exit(127);
        }
        close(out[1]);
        close(err[1]);
        r.started = true;
        std::string bufOut, bufErr;
        char buffer[4096];
        ssize_t n;
        // the checker's output is a few lines: read the two pipes one after the other
        while ((n = read(out[0], buffer, sizeof(buffer))) > 0)
            bufOut.append(buffer, static_cast<size_t>(n));
        while ((n = read(err[0], buffer, sizeof(buffer))) > 0)
            bufErr.append(buffer, static_cast<size_t>(n));
        close(out[0]);
        close(err[0]);
        int status = 0;
        waitpid(pid, &status, 0);
        r.output = bufOut + bufErr;
        r.error = bufErr;
        if (WIFEXITED(status)) {
            r.exited = true;
            r.status = WEXITSTATUS(status);
        }
        else if (WIFSIGNALED(status))
            r.signal = WTERMSIG(status);
        return r;
    }

    bool exists(const std::string &p) {
        struct stat st;
        return stat(p.c_str(), &st) == 0;
    }

    long sizeOf(const std::string &p) {
        struct stat st;
        return stat(p.c_str(), &st) == 0 ? static_cast<long>(st.st_size) : -1;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s <mi_schema> <schema_fixtures directory>\n", argv[0]);
        return 2;
    }
    alarm(120); // a checker that hangs ends the test instead of waiting for ctest's limit
    const std::string tool = argv[1];
    const std::string dir = argv[2];
    int failures = 0;

    if (!exists(tool)) {
        std::fprintf(stderr, "FAIL the checker %s does not exist\n", tool.c_str());
        return 1;
    }
    const std::vector<SRow> rows = readRows(dir + "/cases.txt");
    if (rows.size() < 60) {
        std::fprintf(stderr, "FAIL cases.txt holds %zu rows (a test that reads nothing, or too little, fails)\n", rows.size());
        return 1;
    }

    int counts[3] = {0, 0, 0};
    for (const SRow &row : rows) {
        const bool noSchema = row.schema == "-", noInstance = row.instance == "-";
        // A fixture that a row needs must be there and have content; the rows that test a missing or an empty file name the file on purpose
        bool fixturesOk = true;
        for (const std::string &name : {row.schema, row.instance}) {
            if (name == "-")
                continue;
            const std::string path = dir + "/" + name;
            if (name.rfind("no-such-file", 0) == 0) {
                if (exists(path)) {
                    std::fprintf(stderr, "FAIL row %d: %s must not exist\n", row.line, path.c_str());
                    fixturesOk = false;
                }
            }
            else if (name == "empty.json") {
                if (sizeOf(path) != 0) {
                    std::fprintf(stderr, "FAIL row %d: %s must exist and be empty\n", row.line, path.c_str());
                    fixturesOk = false;
                }
            }
            else if (sizeOf(path) <= 0) {
                std::fprintf(stderr, "FAIL row %d: fixture %s is missing or empty\n", row.line, path.c_str());
                fixturesOk = false;
            }
        }
        if (!fixturesOk) {
            failures++;
            continue;
        }

        std::vector<std::string> args;
        if (!noSchema)
            args.push_back(dir + "/" + row.schema);
        if (!noInstance)
            args.push_back(dir + "/" + row.instance);
        const SRun r = run(tool, args);
        counts[row.expected < 3 ? row.expected : 2]++;
        if (!r.started) {
            std::fprintf(stderr, "FAIL row %d (%s): %s\n", row.line, row.label.c_str(), r.error.c_str());
            failures++;
            continue;
        }
        if (r.signal != 0) {
            std::fprintf(stderr, "FAIL row %d (%s): the checker was ended by signal %d\n", row.line, row.label.c_str(), r.signal);
            failures++;
        }
        else if (!r.exited || r.status != row.expected) {
            std::fprintf(stderr, "FAIL row %d (%s): expected exit %d, got %d\n  %s\n", row.line, row.label.c_str(), row.expected, r.status, r.output.c_str());
            failures++;
        }
        else if (row.expected != 0 && r.error.empty()) {
            std::fprintf(stderr, "FAIL row %d (%s): exit %d with nothing on stderr to say why\n", row.line, row.label.c_str(), row.expected);
            failures++;
        }
        else if (row.expected == 0 && !r.output.empty()) {
            std::fprintf(stderr, "FAIL row %d (%s): a valid instance made output: %s\n", row.line, row.label.c_str(), r.output.c_str());
            failures++;
        }
    }
    // the table must hold every kind of row, so a table cut short cannot pass
    if (counts[0] < 20 || counts[1] < 20 || counts[2] < 10) {
        std::fprintf(stderr, "FAIL the table holds %d accepting, %d refusing and %d error rows\n", counts[0], counts[1], counts[2]);
        failures++;
    }
    if (failures != 0) {
        std::fprintf(stderr, "%d row(s) failed\n", failures);
        return 1;
    }
    std::printf("MachineInterface_SchemaChecker: %zu rows passed (%d accept, %d refuse, %d error)\n", rows.size(), counts[0], counts[1], counts[2]);
    return 0;
}
