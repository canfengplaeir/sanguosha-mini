#pragma once
#include <string>
#include <sstream>
#include <iostream>

// ==================== 控制台输入接口 ====================
// 规则内核只通过 menuReadChoice 读取选择；默认实现读 cin。
// 未来做图形界面 / 网络对战 / 自动化测试时，可实现 ConsoleInput 并通过 setConsoleInput 注入。
class ConsoleInput {
public:
    virtual ~ConsoleInput();
    virtual bool readChoice(int lo, int hi, int &out) = 0; // 返回 false 表示 EOF
    virtual bool readToken(std::string &out) = 0;           // 读取一个原始命令词（数字/字母），false=EOF
};

void setConsoleInput(ConsoleInput* in);
ConsoleInput* consoleInput();

// 菜单专用输入：遇到非法数字时提示并原地重试；只有 EOF 才返回 false
bool menuReadChoice(int lo, int hi, int &out, bool &eof);
// 读取一个原始命令词（出牌阶段的“手牌序号 / z / s / h / 0”直选输入）
bool commandReadToken(std::string &out);

// ==================== RAII 输出捕获 ====================
// 构造时把 std::cout 重定向到内部缓冲区，析构时自动恢复原 rdbuf。
// 用于「AI vs AI 静默模拟」与自动化测试，保证异常/提前 return 时也能恢复输出。
class ScopedCoutCapture {
public:
    ScopedCoutCapture();
    ~ScopedCoutCapture();
    std::string text() const;
private:
    std::streambuf* oldBuf;
    std::ostringstream buffer;
    ScopedCoutCapture(const ScopedCoutCapture&) = delete;
    ScopedCoutCapture& operator=(const ScopedCoutCapture&) = delete;
};

// ==================== 输出事件通道 / 零开销静默输出（v1.4.0） ====================
// EventSink：规则层输出事件的轻量抽象，控制台走 ConsoleEventSink，模拟/评测走 NullEventSink。
class EventSink {
public:
    virtual ~EventSink();
    virtual void emit(const std::string& text) = 0;
};
class ConsoleEventSink : public EventSink {
public:
    void emit(const std::string& text) override;
};
class NullEventSink : public EventSink {
public:
    void emit(const std::string& text) override { (void)text; }
};

// 零拷贝空输出缓冲区：overflow/xsputn 直接成功返回，不分配任何内存
class NullStreambuf : public std::streambuf {
protected:
    int overflow(int c) override { return c; }
    std::streamsize xsputn(const char*, std::streamsize n) override { return n; }
};

// RAII 静默输出：把 std::cout 重定向到 NullStreambuf（与 ScopedCoutCapture 互不干扰）。
// 高频热路径（如 showBothStatus）可先查 isOutputSilent() 直接早退，连字符串拼接都省掉。
class ScopedSilentOutput {
public:
    ScopedSilentOutput();
    ~ScopedSilentOutput();
private:
    std::streambuf* oldBuf;
    NullStreambuf nullBuf;
    ScopedSilentOutput(const ScopedSilentOutput&) = delete;
    ScopedSilentOutput& operator=(const ScopedSilentOutput&) = delete;
};
bool isOutputSilent();
