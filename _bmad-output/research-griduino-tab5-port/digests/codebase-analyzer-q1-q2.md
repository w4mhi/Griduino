# Q1/Q2 digest (codebase analyzer @ a858e2f)
Gates: #error on non-SAMD51 morse_dac.cpp:329-331, model_watchdog.h:70-75; pins only for SAMD_SERIES hardware.h:58-73.
Isolated: touch Griduino.ino:848; morse DACMorseSender; speech Griduino.ino:223,455-459; flash save_restore.cpp:42-44; baro model_baro.h:89,111-117; watchdog; reset cfg_reboot.h:165-166. SD pins unused. Battery/crypto dormant (pcb.begin() commented Griduino.ino:591).
Leaky: concrete Adafruit_ILI9341 type in View view.h:30,40, all views, TextField.cpp:18; GPS.* fields read directly in 6 files; PMTK init model_gps.h:104-157.
Persistence: raw structs save_restore.cpp:153-163; whole Model object model_gps.h:171; ViewTenMileAlert view_ten_mile_alert.h:407; BaroReading float+time_t constants.h:159-163. Breadcrumbs CSV.
Pure logic: grid_helper, date_helper, constants, model_breadcrumbs (2500 x 48 B), view_manager, morse table, unit_test (on-device).
Clashes (inference): ff.h/ff.c, disk_read, dtostrf, abs, Point/Rect/Button.
Views: 25 (view_order.h:33-57), 11 settings. 320x240 defines constants.h:20-23; layout mostly literal; 26 distinct GFX methods; no canvas, no pixel readback. RGB565. FreeSans fonts. TextField erase-and-redraw. Views get only screen coordinates. 4 views switch rotation temporarily for vertical text: view_altimeter.h:347-354, view_events.h:374-381, view_sat_count.h:228-249, view_ten_mile_alert.h:350-357.
Reformat via vendored FatFs, cfg_reformat.h:113-115.
