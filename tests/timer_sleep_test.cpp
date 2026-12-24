#include <cstdint>
#include "tests.hpp"
#include "process.hpp"
#include "exception.hpp"
#include "pic.hpp"
#include "asm/irqflags.hpp"

namespace tests
{
namespace
{

// sleeper が sleep_until_next_tick() を呼ぶ回数 (0.2 秒ぶん)
constexpr uint64_t kSleepTicks = pic::kTimerHz / 5;
// wakeup が届かず sleeper が起きない場合でも、テストを打ち切れるようにする上限 (2 秒)
constexpr uint64_t kTimeoutTicks = pic::kTimerHz * 2;

volatile bool sleeper_done      = false;
volatile uint64_t elapsed_ticks = 0;

void tick_sleeper_thread(void *)
{
    const uint64_t start = exception::timer_tick_count();
    for (uint64_t i = 0; i < kSleepTicks; ++i)
        exception::sleep_until_next_tick();
    elapsed_ticks = exception::timer_tick_count() - start;
    sleeper_done  = true;
}

} // namespace

bool timer_sleep(IConsole *console)
{
    if (process::create_process(tick_sleeper_thread, "tick sleeper") == nullptr)
        return false;

    // sleeper が眠ると Runnable が尽きてここへ戻ってくる。タイマー割り込みで起きるまで
    // hlt で待ち、起きたら yield で sleeper を走らせる (init/main.cpp のアイドルループと同じ形)。
    const uint64_t deadline = exception::timer_tick_count() + kTimeoutTicks;
    while (not sleeper_done && exception::timer_tick_count() < deadline)
    {
        process::yield();
        if (sleeper_done)
            break;
        irq_enable_and_wait();
    }

    // 1 回の sleep_until_next_tick() は少なくとも 1 tick 待つので、合計は kSleepTicks 以上になる。
    // 起こされるのが遅れると多めになるのは許す。
    const bool ok = sleeper_done && elapsed_ticks >= kSleepTicks;

    console->set_color(Color::LightGreen, Color::Black);
    console->puts("[TIMER] ");
    console->set_color(Color::LightGrey, Color::Black);
    if (sleeper_done)
        console->printf("slept %lu times, elapsed %lu ticks\n", kSleepTicks, elapsed_ticks);
    else
        console->printf("sleeper did not wake up within %lu ticks\n", kTimeoutTicks);

    return ok;
}

} // namespace tests
