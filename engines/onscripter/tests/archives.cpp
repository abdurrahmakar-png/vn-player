// Host test for the archive lookup in our ONScripter-Jh patch: games that ship arc.sar and
// arc*.nsa together must find files in all of them. Uses small made-up archives.
#include <sys/stat.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "NsaReader.h"
#include "coding2utf16.h"
#include "sjis2utf16.h"

Coding2UTF16 *coding2utf16 = new SJIS2UTF16();

typedef std::vector<std::pair<std::string, std::string>> Files;
static int failures = 0;

static void be(std::string &s, unsigned v, int n) { while (n--) s += (char)(v >> (8 * n)); }

static void writeArchive(const std::string &path, const Files &files, bool nsa, int pad = 0) {
    std::string table, data;
    for (auto &f : files) {
        table += f.first + '\0';
        if (nsa) table += '\0';
        be(table, data.size(), 4);
        be(table, f.second.size(), 4);
        if (nsa) be(table, f.second.size(), 4);
        data += f.second;
    }
    std::string head(pad, '\0');
    be(head, files.size(), 2);
    be(head, 6 + table.size(), 4);
    std::string all = head + table + data;
    FILE *fp = fopen(path.c_str(), "wb");
    fwrite(all.data(), 1, all.size(), fp);
    fclose(fp);
}

static std::string read(NsaReader &r, const char *name) {
    size_t n = r.getFileLength(name);
    std::string s(n, '?');
    if (n && r.getFile(name, (unsigned char *)&s[0]) != n) return "<short read>";
    return s;
}

static void check(bool ok, const std::string &what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) failures++;
}

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string base = std::string(argv[1]) + "/";
    auto dir = [&](const char *n) { std::string d = base + n + "/"; mkdir(d.c_str(), 0755); return d; };
    const Files sar = {{"IMAGE\\BG\\A.JPG", "sar-a"}, {"BOTH.TXT", "from-sar"}};
    const Files nsa = {{"IMAGE\\TITLE\\TITLE1.PNG", "nsa-title"}, {"BOTH.TXT", "from-nsa"}};
    const Files nsa1 = {{"IMAGE\\TITLE\\TITLEBTN1.PNG", "nsa1-btn"}};
    const int startup = BaseReader::ARCHIVE_TYPE_NS2, command = startup | BaseReader::ARCHIVE_TYPE_NSA;

    for (int pad = 0; pad <= 2; pad++)
        for (int type : {startup, command}) {
            std::string label = " (pad " + std::to_string(pad) + (type == startup ? ", start-up)" : ", nsa command)");
            std::string d = dir("all");
            writeArchive(d + "arc.sar", sar, false);
            writeArchive(d + "arc.nsa", nsa, true, pad);
            writeArchive(d + "arc1.nsa", nsa1, true, pad);
            NsaReader r(type == startup ? 0 : pad, (char *)d.c_str(), type);
            check(r.open() == 0, "opens" + label);
            check(read(r, "image\\bg\\a.jpg") == "sar-a", "file in arc.sar" + label);
            check(read(r, "image\\title\\title1.png") == "nsa-title", "file in arc.nsa" + label);
            check(read(r, "image/title/titlebtn1.png") == "nsa1-btn", "file in arc1.nsa" + label);
            check(read(r, "both.txt") == "from-nsa", "nsa wins over sar" + label);
            check(read(r, "missing.png").empty(), "missing file" + label);
            check(r.getNumFiles() == 5, "file count" + label);
            check(std::string(r.getFileByIndex(3).name) == "IMAGE\\BG\\A.JPG", "file by index" + label);
        }

    std::string s = dir("saronly");
    writeArchive(s + "arc.sar", sar, false);
    for (int type : {startup, command}) {
        NsaReader r(0, (char *)s.c_str(), type);
        check(r.open() == 0 && read(r, "both.txt") == "from-sar" && r.getNumFiles() == 2, "sar only");
    }
    std::string n = dir("nsaonly");
    writeArchive(n + "arc.nsa", nsa, true);
    {
        NsaReader r(0, (char *)n.c_str(), command);
        check(r.open() == 0 && read(r, "both.txt") == "from-nsa", "nsa only");
        NsaReader r2(0, (char *)n.c_str(), startup);
        check(r2.open() != 0, "nsa only is left to the nsa command at start-up");
    }
    std::string b = dir("damaged");
    writeArchive(b + "arc.sar", sar, false);
    FILE *fp = fopen((b + "arc.nsa").c_str(), "wb");
    for (int i = 0; i < 5000; i++) fputc(0x41 + i % 7, fp);
    fclose(fp);
    {
        NsaReader r(0, (char *)b.c_str(), startup);
        check(r.open() == 0 && read(r, "both.txt") == "from-sar", "unreadable arc.nsa is ignored at start-up");
    }
    printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
