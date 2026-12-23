#include "Source.h"

#include <cctype>

#include <cstdio>
#include <cstdlib>

std::mutex &diagnosticLock() {
    static std::mutex m;
    return m;
}

void compileFailed() { throw CompileFailed(); }

Source::Source(std::string name, std::string text)
    : name_(std::move(name)), text_(std::move(text)) {
    if (text_.empty() || text_.back() != '\n') text_.push_back('\n');
    files_.push_back(name_);
}

Source::Source(std::string name, std::string text, std::vector<std::string> files,
               std::vector<Line> lines)
    : name_(std::move(name)), text_(std::move(text)),
      files_(std::move(files)), lines_(std::move(lines)) {
    if (text_.empty() || text_.back() != '\n') text_.push_back('\n');

    if (files_.empty()) files_.push_back(name_);
}

Source Source::fromFile(const std::string &path) {
    std::FILE *fp = std::fopen(path.c_str(), "rb");
    if (!fp) {
        {
            std::lock_guard<std::mutex> hold(diagnosticLock());
            std::fprintf(stderr, "cannot open %s\n", path.c_str());
        }
        compileFailed();
    }
    std::string buf;
    char chunk[4096];
    std::size_t n;
    while ((n = std::fread(chunk, 1, sizeof chunk, fp)) > 0) buf.append(chunk, n);
    std::fclose(fp);
    // A UTF-8 byte order mark opens many a Windows-saved file, and it is not part of the program -
    // [lex.phases]/1 maps the source to the basic character set first, and cl and clang both drop
    // it (1.27, 2026-10-21, review of 1.25, item 3: it was read as a stray '#' on line 1).
    if (buf.compare(0, 3, "\xEF\xBB\xBF") == 0) buf.erase(0, 3);
    return Source(path, std::move(buf));
}

void Source::indexLines() const {
    lineStarts_.push_back(0);
    for (std::size_t i = 0; i < text_.size(); i++)
        if (text_[i] == '\n' && i + 1 < text_.size()) lineStarts_.push_back(i + 1);
}

void Source::lineAt(std::size_t pos, int *line, std::size_t *start) const {
    if (lineStarts_.empty()) indexLines();

    std::size_t lo = 0, hi = lineStarts_.size() - 1;
    while (lo < hi) {
        std::size_t mid = lo + (hi - lo + 1) / 2;
        if (lineStarts_[mid] <= pos) lo = mid; else hi = mid - 1;
    }
    *line = static_cast<int>(lo) + 1;
    *start = lineStarts_[lo];
}

int Source::packAt(std::size_t pos) const {
    if (packs_.empty()) return 0;
    int line;
    std::size_t start;
    lineAt(pos, &line, &start);
    int value = 0;
    for (std::size_t i = 0; i < packs_.size(); i++)
        if (packs_[i].line < static_cast<std::size_t>(line)) value = packs_[i].value;
    return value;
}

Source::Place Source::locate(std::size_t pos) const {
    if (pos > text_.size()) pos = text_.size();

    int lineNo = 1;
    std::size_t lineStart = 0;
    lineAt(pos, &lineNo, &lineStart);

    Place at;
    at.file = 0;
    at.line = lineNo;
    at.column = static_cast<int>(pos - lineStart) + 1;

    if (!lines_.empty() && static_cast<std::size_t>(lineNo) <= lines_.size()) {
        const Line &l = lines_[static_cast<std::size_t>(lineNo) - 1];
        if (l.file >= 0 && static_cast<std::size_t>(l.file) < files_.size())
            at.file = l.file;
        at.line = l.line;
    }
    return at;
}

std::string Source::where(std::size_t pos) const {
    if (pos > text_.size()) pos = text_.size();
    const Place at = locate(pos);
    return files_[static_cast<std::size_t>(at.file)] + ":" + std::to_string(at.line) + ":" +
           std::to_string(at.column);
}

// An unnamed template parameter is bound as `$tp<n>`, which no source can spell; a message says which it is.
static std::string readableNames(const std::string &message) {
    std::string out;
    for (std::size_t i = 0; i < message.size(); i++) {
        std::size_t j = i + 4;
        if (message.compare(i, 4, "'$tp") == 0 && j < message.size() &&
            std::isdigit(static_cast<unsigned char>(message[j]))) {
            unsigned long n = 0;
            for (; j < message.size() && std::isdigit(static_cast<unsigned char>(message[j])); j++)
                n = n * 10 + static_cast<unsigned long>(message[j] - '0');
            if (j < message.size() && message[j] == '\'') {
                out += "unnamed template parameter " + std::to_string(n + 1);
                i = j;
                continue;
            }
        }
        out += message[i];
    }
    return out;
}


// **An error that lands on one of TI's C6000 extensions says whose it is** (the electrical engineer's trial of
// cpp11 1.83: `interrupt void isr(void)` was "expected a type", `restrict` "expected ','", `_sadd` a function with
// no prototype). Only where an error is already reported: these are ordinary names to ISO C and C++, and a program
// may use them so. The word under the error's position, and what to write instead.
static std::string tiExtensionNote(const std::string &text, std::size_t pos) {
    auto ident = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    auto wordAt = [&](std::size_t p) -> std::string {
        if (p >= text.size() || !ident(text[p])) return std::string();
        std::size_t from = p, to = p;
        while (from > 0 && ident(text[from - 1])) from--;
        while (to < text.size() && ident(text[to])) to++;
        return text.substr(from, to - from);
    };
    auto keyword = [](const std::string &w) -> std::string {
        if (w == "interrupt" || w == "__interrupt")
            return "'" + w + "' is TI's word for an interrupt service routine: it goes before a function at namespace "
                   "scope that returns void and takes nothing - interrupt void isr() - and nowhere else";
        if (w == "cregister")
            return "'cregister' is TI's word for a control register: it goes in a declaration at namespace scope - extern "
                   "cregister volatile unsigned int CSR; - and nowhere else";
        if (w == "restrict" || w == "__restrict" || w == "__restrict__")
            return "'" + w + "' is C99's and TI's pointer qualifier, not C++11's: cpp11 reads it just after a '*', before the "
                   "declared name, and ignores it; anywhere else 'restrict' is an ordinary name. If the qualifier was "
                   "meant here, leave it out: it only promises the compiler that two pointers do not alias";
        if (w == "near" || w == "far" || w == "__near" || w == "__far")
            return "'" + w + "' is a keyword of TI's C6000 compiler (the data's memory model), which GRIDE's compilers "
                   "do not have - leave it out";
        return std::string();
    };
    auto intrinsic = [](const std::string &w) -> std::string {
        static const char *const kIntrinsics[] = {
            "_abs", "_abs2", "_add2", "_add4", "_amem2", "_amem4", "_amem8", "_amemd8", "_avg2", "_bitc4", "_bitr",
            "_clr", "_cmpeq2", "_cmpgt2", "_deal", "_dotp2", "_dotpn2", "_dotpsu4", "_dotpu4", "_ext", "_extu", "_ftoi",
            "_hi", "_itod", "_itof", "_labs", "_lmbd", "_lnorm", "_lo", "_lsadd", "_lssub", "_max2", "_mem2", "_mem4",
            "_mem8", "_memd8", "_min2", "_mpy", "_mpy2", "_mpyh", "_mpyhl", "_mpylh", "_mpysp2dp", "_mpyu", "_mvd",
            "_nassert", "_norm", "_pack2", "_packh2", "_packlh2", "_rotl", "_sadd", "_sadd2", "_sat", "_set", "_shfl",
            "_smpy", "_smpyh", "_spack2", "_sshl", "_ssub", "_ssub2", "_sub2", "_sub4", "_subc", "_swap4", nullptr };
        for (const char *const *i = kIntrinsics; *i != nullptr; i++)
            if (w == *i)
                return "'" + w + "' is an intrinsic of TI's C6000 compiler (one instruction), and GRIDE's compilers "
                       "have none of them - write what it does in C";
        return std::string();
    };
    // the word under the error: `interrupt void isr(void)`, `_sadd(a, b)`
    const std::string here = wordAt(pos);
    std::string note = keyword(here);
    if (note.empty()) note = intrinsic(here);
    if (!note.empty()) return note;
    // the word before it: `int * restrict p` is read as far as `p`, restrict having been taken for the name
    std::size_t b = pos < text.size() ? pos : text.size();
    while (b > 0 && (text[b - 1] == ' ' || text[b - 1] == '\t' || text[b - 1] == '*' || text[b - 1] == '&')) b--;
    if (b > 0 && b < pos) {
        note = keyword(wordAt(b - 1));
        if (!note.empty()) return note;
    }
    // a keyword further along the line: `extern cregister volatile unsigned int TSCL;` is refused at its start
    for (std::size_t p = pos; p < text.size() && text[p] != '\n'; ) {
        if (!ident(text[p])) { p++; continue; }
        const std::string w = wordAt(p);
        note = keyword(w);
        if (!note.empty()) return note;
        p += w.size();
    }
    return std::string();
}

void Source::fail(std::size_t pos, const std::string &message) const {
    // Inside a trial nothing is printed and nothing exits.
    if (trials_ > 0) {
        // **The same rule tools/exclusions derives the exclusion list from**, bare "yet" included -
        // which is what catches the mangler's "no Itanium linkage name yet", a limitation that
        // reads nothing like the parser's refusals and is just as much a fact about the compiler.
        const bool unsupported =
            message.find("not supported") != std::string::npos ||
            message.find("not implemented") != std::string::npos ||
            message.find("is C++1") != std::string::npos ||
            message.find(" yet") != std::string::npos;
        throw SubstitutionFailure{ message, unsupported, pos };
    }

    failed_ = true;
    for (const std::string &name : quiet_)
        if (message.find("'" + name + "'") != std::string::npos) compileFailed();
    if (!said_.insert(std::to_string(pos) + message).second) compileFailed();
    errorsReported_++;
    std::string text = described(pos, "error", message);
    const std::string ti = tiExtensionNote(text_, pos);
    if (!ti.empty()) text += described(pos, "note", ti);
    // The chain, innermost first; a deep one keeps both ends, which are the ones read.
    const std::size_t depth = chain_.size();
    for (std::size_t i = 0; i < depth; i++) {
        if (depth > 10 && i == 7) {
            text += "    ... " + std::to_string(depth - 10) + " more instantiations ...\n";
            i = depth - 3;
        }
        const Context &c = chain_[depth - 1 - i];
        if (i > 0 && c.pos == chain_[depth - i].pos && c.what == chain_[depth - i].what) continue;
        text += described(c.pos, "note", c.what);
    }
    {
        std::lock_guard<std::mutex> hold(diagnosticLock());
        std::fwrite(text.data(), 1, text.size(), stderr);
    }
    compileFailed();
}

void Source::warn(std::size_t pos, const std::string &message) const {
    if (trials_ > 0) return;
    const Place at = locate(pos < text_.size() ? pos : text_.size());
    const std::string &file = files_[static_cast<std::size_t>(at.file)];
    for (const std::string &dir : systemDirs_)
        if (file.compare(0, dir.size(), dir) == 0) return;
    if (!said_.insert(std::to_string(pos) + message).second) return;
    const std::string text = described(pos, "warning", message);
    std::lock_guard<std::mutex> hold(diagnosticLock());
    std::fwrite(text.data(), 1, text.size(), stderr);
}

std::string Source::described(std::size_t pos, const char *kind, const std::string &message) const {
    if (pos > text_.size()) pos = text_.size();

    int lineNo = 1;
    std::size_t lineStart = 0;
    lineAt(pos, &lineNo, &lineStart);

    std::size_t lineEnd = text_.find('\n', pos);
    if (lineEnd == std::string::npos) lineEnd = text_.size();

    Place at = locate(pos);
    const std::string &file = files_[static_cast<std::size_t>(at.file)];

    std::string text = file + ":" + std::to_string(at.line) + ":" +
                       std::to_string(at.column) + ": " + kind + ": " +
                       readableNames(message) + "\n";

    // A pragma the preprocessor hands on as a word of its own is shown as the program wrote it.
    std::string shown(text_, lineStart, lineEnd - lineStart);
    const std::string word = "__code_section_named ( ", end = " ) ;";
    const std::size_t w = shown.find(word), e = shown.rfind(end);
    if (w != std::string::npos && e != std::string::npos && e > w)
        shown = shown.substr(0, w) + "#pragma CODE_SECTION(" + shown.substr(w + word.size(), e - w - word.size()) + ")";

    text += "    " + shown + "\n    ";

    for (std::size_t i = lineStart; i < pos; i++)
        text += (text_[i] == '\t') ? '\t' : ' ';
    text += "^\n";
    return text;
}
