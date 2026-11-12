@echo off
rem Race route with the FP exception trap (GT4_FPE_TRAP); log lines "fpe:" in port_arc4\gt4.log.
set GT4_FPE_TRAP=1
if not "%GT4_FPE_X87_RESET%"=="" set GT4_FPE_X87_RESET=%GT4_FPE_X87_RESET%
call "%~dp0route_arcade.cmd" %*
