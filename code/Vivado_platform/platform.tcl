# 
# Usage: To re-create this platform project launch xsct with below options.
# xsct D:\IEEIA_IAIE\Anul_IV\Semestrul_1\Proiecte\Proiect_PATR\Tema8_PATR\code\Vivado_platform\platform.tcl
# 
# OR launch xsct and run below command.
# source D:\IEEIA_IAIE\Anul_IV\Semestrul_1\Proiecte\Proiect_PATR\Tema8_PATR\code\Vivado_platform\platform.tcl
# 
# To create the platform in a different location, modify the -out option of "platform create" command.
# -out option specifies the output directory of the platform project.

platform create -name {Vivado_platform}\
-hw {D:\IEEIA_IAIE\Anul_IV\Semestrul_1\PATR\mb_boolean_freertos\mb_boolean_wrapper.xsa}\
-proc {microblaze_0} -os {freertos10_xilinx} -fsbl-target {psu_cortexa53_0} -out {D:/IEEIA_IAIE/Anul_IV/Semestrul_1/Proiecte/Proiect_PATR/Tema8_PATR/code}

platform write
platform generate -domains 
platform generate
platform generate -domains 
platform active {Vivado_platform}
bsp reload
platform generate -domains 
platform active {Vivado_platform}
platform generate
platform active {Vivado_platform}
platform generate -domains 
platform generate
platform generate
platform generate
platform active {Vivado_platform}
platform config -updatehw {D:/IEEIA_IAIE/Anul_IV/Semestrul_1/PATR/mb_boolean_freertos/mb_boolean_wrapper.xsa}
platform generate -domains 
platform config -updatehw {D:/IEEIA_IAIE/Anul_IV/Semestrul_1/PATR/mb_boolean_freertos/mb_boolean_wrapper.xsa}
platform generate -domains 
platform config -updatehw {D:/IEEIA_IAIE/Anul_IV/Semestrul_1/PATR/mb_boolean_freertos/mb_boolean_wrapper.xsa}
platform generate -domains 
platform config -updatehw {D:/IEEIA_IAIE/Anul_IV/Semestrul_1/PATR/mb_boolean_freertos/mb_boolean_wrapper.xsa}
platform generate -domains 
platform generate
platform generate -domains 
