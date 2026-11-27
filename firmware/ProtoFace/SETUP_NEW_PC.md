# Setting up ProtoFace on a new PC

1. Install the Arduino IDE 2 and add the Teensy boards:
   File > Preferences > Additional boards manager URLs:
   https://www.pjrc.com/teensy/package_teensy_index.json
   then Boards Manager > install "Teensy".
2. Library Manager > install "SmartMatrix".
3. Patch SmartMatrix for the current Teensy compiler (same fix as last time).
   Edit `Arduino/libraries/SmartMatrix/src/MatrixTeensy4Hub75Refresh_Impl.h`
   and delete every `FLASHMEM ` and `DMAMEM ` in that file.

   Linux:
       F=~/Arduino/libraries/SmartMatrix/src/MatrixTeensy4Hub75Refresh_Impl.h
       sed -i 's/FLASHMEM //g; s/DMAMEM //g' "$F"

   Windows: the file is in Documents\Arduino\libraries\SmartMatrix\src\ ;
   open it in Notepad, Find & Replace "FLASHMEM " and "DMAMEM " with nothing, save.
4. Linux only: install the Teensy USB permission rules
       cd /tmp && curl -O https://www.pjrc.com/teensy/00-teensy.rules
       sudo cp /tmp/00-teensy.rules /etc/udev/rules.d/
       sudo udevadm control --reload-rules && sudo udevadm trigger
   then unplug and replug the Teensy.
5. Keep ProtoFace.ino, Boot.h, Logo.h, HUD.h, Remote.h and Expressions.h together in a folder named ProtoFace,
   open ProtoFace.ino, pick Tools > Board > Teensy 4.0, and Upload.

Settings to check at the top of ProtoFace.ino:
- ENABLE_MIC: false while the mic isn't plugged in (a floating pin makes the mouth flap)
- PANEL_ROTATE180 / PANEL_MIRROR: { false, false } / { true, false } matches the head
- HUD.h: ENABLE_HUD, HUD_CONTRAST (keep it low so it doesn't glare off the visor),
  HUD_ROTATE180 if the OLED is mounted upside down. The OLED uses the Wire library
  that comes with Teensyduino, so there's nothing extra to install.
- Remote.h: REMOTE_PINS (fob A, B, C, D in that order; check with RemoteTest),
  ENABLE_REMOTE, BRIGHT_STEPS, MENU_TIMEOUT_MS. Values changed from the remote are saved
  in EEPROM. Changing BRIGHTNESS, TALK_GATE, MIC_THRESHOLD or HUD_CONTRAST in the code
  and uploading again replaces the saved value for that setting.
