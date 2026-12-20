#include "console.h"
using namespace std;

ConsoleInput::~ConsoleInput() {}

namespace {
class StdinConsoleInput : public ConsoleInput {
public:
    virtual bool readChoice(int lo, int hi, int &out) {
        std::string token;
        while (true) {
            if (!(std::cin >> token)) return false;
            std::istringstream iss(token);
            int val = 0;
            char extra = 0;
            if ((iss >> val) && !(iss >> extra) && val >= lo && val <= hi) {
                out = val;
                return true;
            }
            std::cout << "  输入无效，请输入 " << lo << "~" << hi << " 的数字: ";
        }
    }
    virtual bool readToken(std::string &out) {
        return static_cast<bool>(std::cin >> out);
    }
};
StdinConsoleInput g_stdinInput;
ConsoleInput* g_consoleInput = &g_stdinInput;
}

void setConsoleInput(ConsoleInput* in) { g_consoleInput = in ? in : &g_stdinInput; }
ConsoleInput* consoleInput() { return g_consoleInput; }

bool menuReadChoice(int lo, int hi, int &out, bool &eof) {
    eof = false;
    if (consoleInput()->readChoice(lo, hi, out)) return true;
    eof = true;
    return false;
}

bool commandReadToken(std::string &out) {
    return consoleInput()->readToken(out);
}

ScopedCoutCapture::ScopedCoutCapture() {
    oldBuf = std::cout.rdbuf(buffer.rdbuf());
}
ScopedCoutCapture::~ScopedCoutCapture() {
    std::cout.rdbuf(oldBuf);
}
std::string ScopedCoutCapture::text() const { return buffer.str(); }

// ==================== 输出事件通道 / 零开销静默输出（v1.4.0） ====================
namespace {
int g_silentDepth = 0;
}

EventSink::~EventSink() {}
void ConsoleEventSink::emit(const std::string& text) { std::cout << text; }

bool isOutputSilent() { return g_silentDepth > 0; }

ScopedSilentOutput::ScopedSilentOutput() {
    ++g_silentDepth;
    oldBuf = std::cout.rdbuf(&nullBuf);
}
ScopedSilentOutput::~ScopedSilentOutput() {
    std::cout.rdbuf(oldBuf);
    --g_silentDepth;
}
