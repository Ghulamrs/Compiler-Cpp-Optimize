// [strings], [string.conversions], [input.output]: basic_string's members, the numeric conversions, the streams.
// stoi and its family throw invalid_argument and out_of_range ([string.conversions]/2), which until 1.76 they did
// not on Windows: they printed a message and ended the program.
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

int main() {
    // string: made, read, changed
    std::string s = "hello world";
    std::string a(s, 6), b(s, 0, 5), c(3, 'x'), d("abcdef", 3), e(s.begin() + 2, s.begin() + 5), f = { 'i', 'l' }, g(std::move(c));
    std::printf("%s|%s|%s|%s|%s|%s|%d\n", a.c_str(), b.c_str(), d.c_str(), e.c_str(), f.c_str(), g.c_str(), (int)c.size());
    s.append(" again").append(2, '!').append("????", 1).push_back('.');
    s.insert(0, "[");
    s.insert(s.size(), "]").insert(1, 2, '-');
    s.replace(3, 5, "HELLO").replace(s.find("again"), 5, "once");
    s.erase(s.find('?'), 1);
    std::printf("%s %d\n", s.c_str(), (int)s.size());
    std::printf("%d %d %d %d %d %d %d %d\n", (int)s.find("o"), (int)s.rfind("o"), (int)s.find_first_of("aeiou"), (int)s.find_last_of("aeiou"),
                (int)s.find_first_not_of("[-"), (int)s.find_last_not_of(".]!"), (int)(s.find("zzz") == std::string::npos), (int)s.find('w', 5));
    std::printf("%s %s %c %c %c %d %d %d\n", s.substr(3, 5).c_str(), s.substr(s.size() - 3).c_str(), s.front(), s.back(), s.at(3),
                s.compare("[--HELLO"), s.compare(3, 5, "HELLO"), std::string("abc").compare(1, 2, "xbcx", 1, 2));
    try { s.at(100); } catch (const std::out_of_range &) { std::printf("out_of_range\n"); }
    try { s.substr(100); } catch (const std::out_of_range &) { std::printf("out_of_range\n"); }
    std::string t = "abc";
    t += "def"; t += 'g'; t += std::string("hi"); t += { 'j', 'k' };
    t.pop_back();
    t.resize(12, '_'); t.resize(10);
    t.reserve(64); const bool grew = t.capacity() >= 64; t.shrink_to_fit();
    std::string u = t + "+" + 'c' + std::string("s"), w = "x" + t, z = 'y' + std::move(w);
    t.swap(u);
    t.assign(u, 1, 3); u.assign(4, 'q');
    std::printf("%s %s %s %d %d %d %d\n", t.c_str(), u.c_str(), z.c_str(), (int)grew, (int)(t < u), (int)(t == "bcd"), (int)("zz" > u));
    t.clear();
    std::printf("%d %d %d %d\n", (int)t.empty(), (int)u.length(), (int)(u.max_size() > 1000), (int)u.copy(&z[0], 2));
    std::wstring ws = L"wide";
    std::u16string s16 = u"sixteen";
    std::u32string s32 = U"thirty-two";
    ws += L'!';
    std::printf("%d %d %d %d %d\n", (int)ws.size(), (int)s16.size(), (int)s32.size(), (int)(ws.find(L"de") == 2), (int)(s16.substr(0, 3) == u"six"));

    // the conversions
    std::size_t at = 0;
    std::printf("%d %ld %lld %lu %llu %.2f %.3f %d", std::stoi("42"), std::stol("-7"), std::stoll("123456789012"), std::stoul("ff", nullptr, 16),
                std::stoull("777", nullptr, 8), (double)std::stof("1.5"), std::stod("2.125e1"), std::stoi("0x1A", nullptr, 0));
    std::printf(" %d %d\n", std::stoi("  12abc", &at), (int)at);
    try { std::stoi("abc"); } catch (const std::invalid_argument &) { std::printf("invalid_argument\n"); }
    try { std::stoi("99999999999"); } catch (const std::out_of_range &) { std::printf("out_of_range\n"); }
    std::printf("%s %s %s %s %s %s\n", std::to_string(42).c_str(), std::to_string(-7L).c_str(), std::to_string(123456789012LL).c_str(),
                std::to_string(4000000000u).c_str(), std::to_string(1.5).c_str(), std::to_string(2.25f).c_str());
    std::printf("%d %d\n", (int)std::to_wstring(42).size(), (int)(std::to_wstring(1.5) == L"1.500000"));

    // string streams
    std::ostringstream o;
    o << "n=" << 42 << ' ' << 3.25 << ' ' << true << ' ' << std::boolalpha << false << ' ' << std::hex << 255 << ' ' << std::showbase << 255
      << std::dec << ' ' << std::setw(6) << std::setfill('*') << 7 << ' ' << std::left << std::setw(4) << 8 << '|' << std::fixed
      << std::setprecision(2) << 3.14159 << ' ' << std::scientific << 1234.5 << ' ' << std::string("str") << ' ' << 'c' << ' ' << -1L << ' '
      << 18446744073709551615ULL;
    std::printf("%s\n", o.str().c_str());
    std::ostringstream o2;
    o2 << std::uppercase << std::hex << 48879 << ' ' << std::nouppercase << std::oct << 8 << ' ' << std::dec << std::showpos << 5 << ' '
       << std::noshowpos << std::internal << std::setw(6) << -42 << ' ' << std::right << std::setw(5) << "ab" << ' ' << std::defaultfloat
       << 0.1 << ' ' << 1e20 << ' ' << 100000.0 << ' ' << 1234567.0 << std::endl;      // a pointer's text is the implementation's
    std::printf("%s", o2.str().c_str());
    std::istringstream in("12 3.5 word x 0x1f true\nsecond line\nthird");
    int i; double dv; std::string word; char ch; int hx; bool flag;
    in >> i >> dv >> word >> ch >> std::hex >> hx >> std::boolalpha >> flag;
    std::string rest, line2, line3;
    std::getline(in, rest);
    std::getline(in, line2);
    std::getline(in, line3);
    std::printf("%d %.1f %s %c %d %d [%s] [%s] [%s] %d %d\n", i, dv, word.c_str(), ch, hx, (int)flag, rest.c_str(), line2.c_str(), line3.c_str(),
                (int)in.eof(), (int)in.fail());
    std::istringstream bad("abc");
    int n = 5;
    bad >> n;
    std::printf("%d %d %d %d", n, (int)bad.fail(), (int)bad.good(), (int)!bad);
    bad.clear();
    std::string got;
    bad >> got;
    std::printf(" %s %d\n", got.c_str(), (int)bad.eof());
    std::stringstream both;
    both << "a,b;c" << 12;
    std::string part;
    std::vector<std::string> parts;
    while (std::getline(both, part, ',')) parts.push_back(part);
    both.clear(); both.str("7 8"); int p, q; both >> p >> q;
    std::printf("%d %s %s %d %d %d\n", (int)parts.size(), parts[0].c_str(), parts[1].c_str(), p + q, (int)both.tellg(), (int)both.str().size());
    std::istringstream chars("ab cd");
    char c1 = (char)chars.get(), c2 = (char)chars.peek(); chars.ignore(2); char c3; chars.get(c3); chars.unget(); chars.putback('Z');
    char buf[8]; chars.read(buf, 2); buf[2] = 0; chars.seekg(0); chars.getline(buf, 8, ' ');
    std::printf("%c%c%c %s %d\n", c1, c2, c3, buf, (int)chars.gcount());

    // a file, written and read back
    const char *path = "s_str_sweep.tmp";
    {
        std::ofstream out(path);
        out << "line one\n" << 42 << ' ' << 2.5 << '\n';
        out.write("raw", 3);
        std::printf("%d %d\n", (int)out.is_open(), (int)out.tellp());
    }
    {
        std::ifstream inf(path);
        std::string l1; int k; double x; std::string raw;
        std::getline(inf, l1); inf >> k >> x >> raw;
        std::printf("%s %d %.1f %s %d\n", l1.c_str(), k, x, raw.c_str(), (int)inf.eof());
        inf.clear(); inf.seekg(0, std::ios::end);
        std::printf("%d", (int)inf.tellg());
        std::fstream rw(path, std::ios::in | std::ios::out | std::ios::app);
        rw << "+";
        rw.seekg(0); std::string first; rw >> first;
        std::ifstream none("no-such-file.tmp");
        std::printf(" %s %d %d\n", first.c_str(), (int)none.is_open(), (int)none.fail());
    }
    std::remove(path);
    std::cout << "cout " << 1 << std::endl;
    std::cerr.flush();
    std::cout.width(5); std::cout.fill('.'); std::cout << 9 << "\n";
    std::cout << std::flush;
    return 0;
}
