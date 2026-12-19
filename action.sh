#!/system/bin/sh
cd /data/adb/modules/eta_dock10_338
if [ -e pause ]; then rm -f pause; echo Resumed; else touch pause; echo Paused; fi
