uC/OS-III 移植跑马灯实验（野火 STM32F103VET6 指南者）

1. 实验内容
- 基于 Keil MDK5 移植 Micrium uC/OS-III 到野火 STM32F103VET6 指南者开发板。
- 启动文件 Libraries\CMSIS\startup\startup_stm32f10x_hd.s 中将向量表的 PendSV_Handler 和 SysTick_Handler 替换为 OS_CPU_PendSVHandler 和 OS_CPU_SysTickHandler。
- 在起始任务 AppTaskStart 中完成 NVIC 分组（NVIC_PriorityGroup_4）、GPIO LED 初始化、CPU 与 1000 Hz SysTick 时基初始化、内存模块及统计任务初始化，随后创建三个 LED 任务并向 LED1 发送初始任务信号量后删除自身。
- 三个任务通过 uC/OS-III 任务内建信号量（OSTaskSemPend / OSTaskSemPost）接力同步，配合阻塞延时 OSTimeDlyHMSM（每步 500 ms），实现红(PB5) -> 绿(PB0) -> 蓝(PB1) 循环跑马灯。

2. 硬件引脚
- LED1（红灯）：PB5，低电平点亮
- LED2（绿灯）：PB0，低电平点亮
- LED3（蓝灯）：PB1，低电平点亮

3. 编译与烧录
- 打开 Project\RVMDK\uCOSIII_Marquee.uvprojx（Target: uCOSIII_Marquee_F103VE）。
- 默认调试器为 CMSIS-DAP（SWD 模式），编译后生成 Project\RVMDK\Objects\uCOSIII_Marquee.axf 与 .hex。
