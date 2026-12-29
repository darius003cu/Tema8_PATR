# Usage with Vitis IDE:
# In Vitis IDE create a Single Application Debug launch configuration,
# change the debug type to 'Attach to running target' and provide this 
# tcl script in 'Execute Script' option.
# Path of this script: D:\IEEIA_IAIE\Anul_IV\Semestrul_1\Proiecte\Proiect_PATR\Tema8_PATR\code\tema8_CD_6404_system\_ide\scripts\debugger_tema8_cd_6404-default.tcl
# 
# 
# Usage with xsct:
# To debug using xsct, launch xsct and run below command
# source D:\IEEIA_IAIE\Anul_IV\Semestrul_1\Proiecte\Proiect_PATR\Tema8_PATR\code\tema8_CD_6404_system\_ide\scripts\debugger_tema8_cd_6404-default.tcl
# 
connect -url tcp:127.0.0.1:3121
targets -set -filter {jtag_cable_name =~ "RealDigital Boo 8872482001A9A" && level==0 && jtag_device_ctx=="jsn1-0362f093-0"}
fpga -file D:/IEEIA_IAIE/Anul_IV/Semestrul_1/Proiecte/Proiect_PATR/Tema8_PATR/code/tema8_CD_6404/_ide/bitstream/mb_boolean_wrapper.bit
targets -set -nocase -filter {name =~ "*microblaze*#0" && bscan=="USER2" }
loadhw -hw D:/IEEIA_IAIE/Anul_IV/Semestrul_1/Proiecte/Proiect_PATR/Tema8_PATR/code/Vivado_platform/export/Vivado_platform/hw/mb_boolean_wrapper.xsa -regs
configparams mdm-detect-bscan-mask 2
targets -set -nocase -filter {name =~ "*microblaze*#0" && bscan=="USER2" }
rst -system
after 3000
targets -set -nocase -filter {name =~ "*microblaze*#0" && bscan=="USER2" }
dow D:/IEEIA_IAIE/Anul_IV/Semestrul_1/Proiecte/Proiect_PATR/Tema8_PATR/code/tema8_CD_6404/Debug/tema8_CD_6404.elf
bpadd -addr &main
