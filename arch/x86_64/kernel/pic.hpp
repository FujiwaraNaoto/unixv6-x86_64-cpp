
#ifndef KERNEL_PIC_HPP
#define KERNEL_PIC_HPP
#include <cstdint>


namespace pic
{

// タイマー割り込み (PIT チャネル 0) の周波数。1 tick = 1000 / kTimerHz ミリ秒
constexpr uint32_t kTimerHz = 100;

void InitializePIC(uint8_t offset1, uint8_t offset2);
void InitializePIT(uint32_t hz);
void mask_irq(uint8_t irq);
void unmask_irq(uint8_t irq);
void send_eoi(uint8_t irq);

} // namespace pic

#endif // KERNEL_PIC_HPP
