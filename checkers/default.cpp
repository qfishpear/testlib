// testlib reference implementation. Lyrio bundled ``type: default`` uses default-fast.cpp instead.
#include "testlib.h"
#include <string>

using namespace std;

// Remove trailing whitespace (spaces and tabs) from a string
string rtrim(const string& s) {
    size_t end = s.find_last_not_of(" \t\r\n");
    if (end == string::npos)
        return "";
    return s.substr(0, end + 1);
}

int main(int argc, char *argv[]) {
    setName("compare files line by line, ignoring trailing whitespace");
    inf.maxFileSize = 256 * 1024 * 1024;
    ouf.maxFileSize = 256 * 1024 * 1024;
    ans.maxFileSize = 256 * 1024 * 1024;
    registerTestlibCmd(argc, argv);

    string strAnswer;

    int n = 0;
    while (!ans.eof()) {
        std::string j = ans.readLine();

        if (j.empty() && ans.eof())
            break;

        string p = ouf.readLine();
        strAnswer = p;

        n++;

        // Compare lines after removing trailing whitespace
        string jTrimmed = rtrim(j);
        string pTrimmed = rtrim(p);

        if (jTrimmed != pTrimmed)
            quitf(_wa, "%d%s line differ - expected: '%s', found: '%s'", n, englishEnding(n).c_str(),
                  compress(j).c_str(), compress(p).c_str());
    }

    if (n == 1)
        quitf(_ok, "single line: '%s'", compress(strAnswer).c_str());

    quitf(_ok, "%d lines", n);
}
