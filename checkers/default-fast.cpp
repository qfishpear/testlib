// Bundled ``type: default`` checker (Lyrio reads this file, not default.cpp).
// Same behavior as default.cpp + testlib.h with -DZERO_EXIT_CODE_ON_WRONG; no testlib.h include.
// For faster compile speed.
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

const int EOFC = -1;
const int LF = 10;
const int CR = 13;
const int SPACE = 32;
const int TAB = 9;

enum TResult {
    _ok = 0,
    _wa = 1,
    _pe = 2,
    _fail = 3,
    _dirt = 4,
};

enum TMode {
    _input,
    _output,
    _answer,
};

enum TTestlibMode {
    _checker,
};

static TTestlibMode testlibMode = _checker;
static string resultName;
static bool appesMode = false;
static string checkerName = "unknown checker";

static inline bool isBlanks(int c) {
    return c == LF || c == CR || c == SPACE || c == TAB;
}

static string trim(const string &s) {
    if (s.empty())
        return s;

    int left = 0;
    while (left < int(s.length()) && isBlanks(s[left]))
        left++;
    if (left >= int(s.length()))
        return "";

    int right = int(s.length()) - 1;
    while (right >= 0 && isBlanks(s[right]))
        right--;
    if (right < 0)
        return "";

    return s.substr(left, right - left + 1);
}

static string __testlib_part(const string &s) {
    string t;
    for (size_t i = 0; i < s.length(); i++)
        if (s[i] != '\0')
            t += s[i];
        else
            t += '~';
    if (t.length() <= 64)
        return t;
    return t.substr(0, 30) + "..." + t.substr(s.length() - 31, 31);
}

static inline string compress(const string &s) {
    return __testlib_part(s);
}

static string englishEnding(int x) {
    x %= 100;
    if (x / 10 == 1)
        return "th";
    if (x % 10 == 1)
        return "st";
    if (x % 10 == 2)
        return "nd";
    if (x % 10 == 3)
        return "rd";
    return "th";
}

static void __testlib_set_binary(FILE *file) {
#if defined(O_BINARY)
    _setmode(_fileno(file), O_BINARY);
#endif
    (void)file;
}

static FILE *testlib_fopen_(const char *path, const char *mode) {
    return fopen(path, mode);
}

class InputStreamReader {
public:
    virtual ~InputStreamReader() {}
    virtual int curChar() = 0;
    virtual int nextChar() = 0;
    virtual void skipChar() = 0;
    virtual void unreadChar(int c) = 0;
    virtual bool eof() = 0;
    virtual int getLine() = 0;
    virtual void close() = 0;
};

class BufferedFileInputStreamReader : public InputStreamReader {
private:
    static const size_t BUFFER_SIZE = 2000000;
    static const size_t MAX_UNREAD_COUNT = BUFFER_SIZE / 2;

    FILE *file;
    string name;
    int line;

    char *buffer;
    bool *isEof;
    int bufferPos;
    size_t bufferSize;

    bool refill() {
        if (file == NULL)
            fprintf(stderr, "FAIL BufferedFileInputStreamReader: file == NULL (%s)\n", name.c_str()), exit(3);

        if (bufferPos >= int(bufferSize)) {
            size_t readSize = fread(
                buffer + MAX_UNREAD_COUNT,
                1,
                BUFFER_SIZE - MAX_UNREAD_COUNT,
                file);

            if (readSize < BUFFER_SIZE - MAX_UNREAD_COUNT && ferror(file))
                fprintf(stderr, "FAIL BufferedFileInputStreamReader: unable to read (%s)\n", name.c_str()), exit(3);

            bufferSize = MAX_UNREAD_COUNT + readSize;
            bufferPos = int(MAX_UNREAD_COUNT);
            memset(isEof + MAX_UNREAD_COUNT, 0, sizeof(isEof[0]) * readSize);

            return readSize > 0;
        }
        return true;
    }

    char increment() {
        char c = buffer[bufferPos++];
        if (c == LF)
            line++;
        return c;
    }

public:
    BufferedFileInputStreamReader(FILE *file_, const string &name_) : file(file_), name(name_), line(1) {
        buffer = new char[BUFFER_SIZE];
        isEof = new bool[BUFFER_SIZE];
        bufferSize = MAX_UNREAD_COUNT;
        bufferPos = int(MAX_UNREAD_COUNT);
    }

    ~BufferedFileInputStreamReader() override {
        delete[] buffer;
        delete[] isEof;
    }

    int curChar() override {
        if (!refill())
            return EOFC;
        return isEof[bufferPos] ? EOFC : buffer[bufferPos];
    }

    int nextChar() override {
        if (!refill())
            return EOFC;
        return isEof[bufferPos] ? EOFC : increment();
    }

    void skipChar() override {
        increment();
    }

    void unreadChar(int c) override {
        bufferPos--;
        if (bufferPos < 0)
            fprintf(stderr, "FAIL BufferedFileInputStreamReader::unreadChar(int): bufferPos < 0\n"), exit(3);
        isEof[bufferPos] = (c == EOFC);
        buffer[bufferPos] = char(c);
        if (c == LF)
            line--;
    }

    bool eof() override {
        return !refill() || EOFC == curChar();
    }

    int getLine() override {
        return line;
    }

    void close() override {
        if (file != NULL) {
            fclose(file);
            file = NULL;
        }
    }
};

class InStream {
public:
    static const char OPEN_BRACKET = char(11);
    static const char CLOSE_BRACKET = char(17);

    InputStreamReader *reader;
    int lastLine;
    bool opened;
    string name;
    TMode mode;
    bool strict;
    size_t maxFileSize;
    size_t maxMessageLength;

    InStream() : reader(NULL), lastLine(-1), opened(false), mode(_input), strict(false),
                 maxFileSize(128 * 1024 * 1024), maxMessageLength(32000) {}

    ~InStream() {
        if (opened)
            close();
    }

    void close() {
        if (reader != NULL) {
            reader->close();
            delete reader;
            reader = NULL;
        }
        opened = false;
    }

    void reset(FILE *file = NULL) {
        if (opened)
            close();

        if (file == NULL)
            file = testlib_fopen_(name.c_str(), "rb");

        if (file == NULL) {
            if (mode == _output)
                quit(_pe, (string("Output file not found: \"") + name + "\"").c_str());
            if (mode == _answer)
                quit(_fail, (string("Answer file not found: \"") + name + "\"").c_str());
            opened = false;
            reader = NULL;
            return;
        }

        opened = true;
        __testlib_set_binary(file);
        reader = new BufferedFileInputStreamReader(file, name);
    }

    void init(const string &fileName, TMode mode_) {
        opened = false;
        name = fileName;
        mode = mode_;

        ifstream stream;
        stream.open(fileName.c_str(), ios::in);
        if (stream.is_open()) {
            stream.seekg(0, ios::end);
            size_t fileSize = size_t(stream.tellg());
            stream.close();
            if (fileSize > maxFileSize)
                quitf(_pe, "File size exceeds %d bytes, size is %d", int(maxFileSize), int(fileSize));
        }

        reset();
    }

    bool eof() {
        if (!strict && reader == NULL)
            return true;
        return reader->eof();
    }

    void skipBlanks() {
        while (isBlanks(reader->curChar()))
            reader->skipChar();
    }

    bool seekEof() {
        if (!strict && reader == NULL)
            return true;
        skipBlanks();
        return eof();
    }

    bool eoln() {
        if (!strict && reader == NULL)
            return true;

        int c = reader->nextChar();

        if (!strict) {
            if (c == EOFC)
                return true;

            if (c == CR) {
                c = reader->nextChar();
                if (c != LF) {
                    reader->unreadChar(c);
                    reader->unreadChar(CR);
                    return false;
                }
                return true;
            }

            if (c == LF)
                return true;

            reader->unreadChar(c);
            return false;
        }

        if (c != LF) {
            reader->unreadChar(c);
            return false;
        }
        return true;
    }

    void readStringTo(string &result) {
        if (reader == NULL)
            quit(_pe, "Expected line");

        result.clear();

        for (;;) {
            int cur = reader->curChar();

            if (cur == LF || cur == EOFC)
                break;

            if (cur == CR) {
                cur = reader->nextChar();
                if (reader->curChar() == LF) {
                    reader->unreadChar(cur);
                    break;
                }
            }

            lastLine = reader->getLine();
            result += char(reader->nextChar());
        }

        eoln();
    }

    string readLine() {
        string result;
        readStringTo(result);
        return result;
    }

    void skipBom() {
        const string utf8Bom = "\xEF\xBB\xBF";
        size_t index = 0;
        while (index < utf8Bom.size() && curChar() == utf8Bom[index]) {
            index++;
            skipChar();
        }
        if (index < utf8Bom.size()) {
            while (index != 0) {
                unreadChar(utf8Bom[index - 1]);
                index--;
            }
        }
    }

    int curChar() {
        return reader->curChar();
    }

    void skipChar() {
        reader->skipChar();
    }

    void unreadChar(int c) {
        reader->unreadChar(c);
    }

    static string __testlib_toPrintableMessage(const string &message) {
        int openPos = -1, closePos = -1;
        for (size_t i = 0; i < message.length(); i++) {
            if (message[i] == OPEN_BRACKET) {
                if (openPos == -1)
                    openPos = int(i);
                else
                    openPos = INT_MAX;
            }
            if (message[i] == CLOSE_BRACKET) {
                if (closePos == -1)
                    closePos = int(i);
                else
                    closePos = INT_MAX;
            }
        }
        if (openPos != -1 && openPos != INT_MAX && closePos != -1 && closePos != INT_MAX && openPos < closePos) {
            string result(message);
            result[openPos] = '(';
            result[closePos] = ')';
            return result;
        }
        return message;
    }

    [[noreturn]] void quit(TResult result, const char *msg);
    [[noreturn]] void quitf(TResult result, const char *format, ...);
};

InStream inf, ouf, ans;

static int resultExitCode(TResult r) {
#ifdef ZERO_EXIT_CODE_ON_WRONG
    (void)r;
    return 0;
#else
    if (r == _ok)
        return 0;
    if (r == _wa)
        return 1;
    if (r == _pe || r == _dirt)
        return 2;
    return 3;
#endif
}

[[noreturn]] static void halt(int exitCode) {
    exit(exitCode);
}

[[noreturn]] void InStream::quit(TResult result, const char *msg) {
    string message(msg);
    message = trim(message);

    if (message.length() > maxMessageLength) {
        string warn = "message length exceeds " + to_string(maxMessageLength)
                      + ", the message is truncated: ";
        message = warn + message.substr(0, maxMessageLength - warn.length());
    }

    if (result == _ok && !ouf.seekEof())
        quit(_dirt, "Extra information in the output file");

    const char *errorName;
    switch (result) {
    case _ok:
        errorName = "ok ";
        break;
    case _wa:
        errorName = "wrong answer ";
        break;
    case _pe:
    case _dirt:
        errorName = "wrong output format ";
        break;
    case _fail:
        errorName = "FAIL ";
        break;
    default:
        errorName = "FAIL ";
        break;
    }

    if (resultName.empty()) {
        fprintf(stderr, "%s", errorName);
        fprintf(stderr, "%s", __testlib_toPrintableMessage(message).c_str());
        fprintf(stderr, "\n");
    }

    inf.close();
    ouf.close();
    ans.close();

    halt(resultExitCode(result == _dirt ? _pe : result));
}

[[noreturn]] void InStream::quitf(TResult result, const char *format, ...) {
    char buf[32000];
    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    quit(result, buf);
}

[[noreturn]] static void quit(TResult result, const char *msg) {
    ouf.quit(result, msg);
}

[[noreturn]] static void quit(TResult result, const string &msg) {
    ouf.quit(result, msg.c_str());
}

[[noreturn]] static void quitf(TResult result, const char *format, ...) {
    char buf[32000];
    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    quit(result, buf);
}

static void registerTestlibCmd(int argc, char *argv[]) {
    testlibMode = _checker;

    vector<string> args(1, argv[0]);
    for (int i = 1; i < argc; i++) {
        if (!strcmp("--testset", argv[i])) {
            if (i + 1 < argc && strlen(argv[i + 1]) > 0)
                ++i;
            else
                quit(_fail, "Expected testset after --testset command line parameter");
        } else if (!strcmp("--group", argv[i])) {
            if (i + 1 < argc)
                ++i;
            else
                quit(_fail, "Expected group after --group command line parameter");
        } else
            args.push_back(argv[i]);
    }

    argc = int(args.size());
    if (argc < 4 || argc > 6) {
        quit(_fail, string("Program must be run with the following arguments: ")
                 + "[--testset testset] [--group group] <input-file> <output-file> <answer-file> [<report-file> [<-appes>]]"
                 + "\nUse \"--help\" to get help information");
    }

    if (argc == 4) {
        resultName = "";
        appesMode = false;
    }

    if (argc == 5) {
        resultName = args[4];
        appesMode = false;
    }

    if (argc == 6) {
        if (args[5] != "-APPES" && args[5] != "-appes") {
            quit(_fail, string("Program must be run with the following arguments: ")
                     + "<input-file> <output-file> <answer-file> [<report-file> [<-appes>]]");
        }
        resultName = args[4];
        appesMode = true;
    }
    (void)appesMode;

    inf.init(args[1], _input);
    ouf.init(args[2], _output);
    ouf.skipBom();
    ans.init(args[3], _answer);
}

static string rtrim(const string &s) {
    size_t end = s.find_last_not_of(" \t\r\n");
    if (end == string::npos)
        return "";
    return s.substr(0, end + 1);
}

int main(int argc, char *argv[]) {
    checkerName = "compare files line by line, ignoring trailing whitespace";
    registerTestlibCmd(argc, argv);

    string strAnswer;
    int n = 0;

    while (!ans.eof()) {
        string j = ans.readLine();

        if (j.empty() && ans.eof())
            break;

        string p = ouf.readLine();
        strAnswer = p;

        n++;

        if (rtrim(j) != rtrim(p))
            quitf(_wa, "%d%s line differ - expected: '%s', found: '%s'", n, englishEnding(n).c_str(),
                  compress(j).c_str(), compress(p).c_str());
    }

    if (n == 1)
        quitf(_ok, "single line: '%s'", compress(strAnswer).c_str());

    quitf(_ok, "%d lines", n);
}
