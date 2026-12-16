Max on Android - launcher and auto-start
=========================================

What's in this folder:

  max_widget.sh   - one-tap launcher. With the free "Termux:Widget" app,
                    this becomes a real home-screen icon labeled "Max".
                    Tap it, Max wakes up. No terminal typing.

  max_boot.sh     - auto-start. With the free "Termux:Boot" app, Max
                    starts himself every time the phone boots - no tap,
                    no cable, no internet needed.

One-time setup (about 5 minutes):

1. Install from F-Droid (both free, both by the Termux team):
   - Termux
   - Termux:Widget
   - Termux:Boot
   (Play Store versions are outdated; F-Droid is the safe source.)

2. Open Termux once and run the travel-pack setup:
      termux-setup-storage
      bash /sdcard/Download/Max/phone_setup.sh

3. Copy the launcher into place (Termux:Widget reads from ~/.shortcuts):
      mkdir -p ~/.shortcuts
      cp /sdcard/Download/Max/android/max_widget.sh ~/.shortcuts/Max
      chmod +x ~/.shortcuts/Max

4. Copy the boot script into place (Termux:Boot reads from ~/.termux/boot):
      mkdir -p ~/.termux/boot
      cp /sdcard/Download/Max/android/max_boot.sh ~/.termux/boot/
      chmod +x ~/.termux/boot/max_boot.sh
   Then RESTART the phone once so Termux:Boot notices it.

5. Optional: long-press your home screen > Widgets > Termux:Widget >
   drag "Max" onto the home screen. Now he's an icon, like any app.

After this, Max lives on the phone permanently:
- boots himself when the phone turns on
- one tap from the home screen any other time
- keeps his own memories on the phone (data/ folder)
- works offline
- and he only leaves when YOU tell him "Max, leave this device".

Honest note: this is not a Play-Store-style APK. Building a real signed
APK needs the Android SDK (several GB, Android Studio). The Termux
approach gives the same result - Max as an icon that launches him and
starts on boot - without the giant download.
