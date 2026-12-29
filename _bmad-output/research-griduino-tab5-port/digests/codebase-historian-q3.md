# Q3 digest (lead, inline)
- key: origin/rp2040 (tip 19be12d) and origin/stm32 (tip c2a5511) are ancestors of a858e2f; 0 commits ahead.
- key: rp2040 merged 5c5c3b2 2023-01-21; shelved 7e62db8 2023-11-30 "snapshot code as we shelve our rp2040 version"; RP2040 pins removed from hardware.h 9134b9f 2026-11-01; from morse_dac.h 8c66cc9 2026-11-25.
- Remaining RP2040 branches exclude DAC, speech and volume: Griduino.ino:199,211,218 ; cfg_volume.h:43,138.
- ESP32 branches exist only as a compile warning (Griduino.ino:136) and flash transport (flash_config.h:35-38); hardware.h:58 defines pins only for SAMD_SERIES.
- No STM32 match in root source or md at a858e2f; stm32 branch has no unique commits.
