#!/bin/bash
# ios/simulator_speech.sh APP LOGS -- starts the app on a new iPhone simulator, without a ROM, and looks whether the setup window
# speaks.  There is no VoiceOver there: EIDOS_PRISM asks for speech, and Prism takes the system's voice.
set -u; app=$1; logs=$2; mkdir -p "$logs"
rt=$(xcrun simctl list runtimes -j | python3 -c 'import json,sys; r=[x for x in json.load(sys.stdin)["runtimes"] if x["isAvailable"] and x["name"].startswith("iOS")]; print(r[-1]["identifier"])')
ty=$(xcrun simctl list devicetypes -j | python3 -c 'import json,sys; r=[x for x in json.load(sys.stdin)["devicetypes"] if x["name"].startswith("iPhone 1")]; print(r[-1]["identifier"])')
echo "$rt $ty"; id=$(xcrun simctl create eidos-speech "$ty" "$rt"); xcrun simctl boot "$id"; xcrun simctl bootstatus "$id" -b > /dev/null
xcrun simctl install "$id" "$app" || exit 1
lib="$(xcrun simctl get_app_container "$id" org.projectholon.eidos)/Frameworks/libprism.dylib"
SIMCTL_CHILD_EIDOS_PRISM="$lib" SIMCTL_CHILD_EIDOS_MOBILE_CONSOLE=1 SIMCTL_CHILD_EIDOS_ACCESS_TRACE=1 xcrun simctl launch --console-pty "$id" org.projectholon.eidos > "$logs/console.txt" 2>&1 &
sleep 75; xcrun simctl io "$id" screenshot "$logs/setup.png"; xcrun simctl terminate "$id" org.projectholon.eidos; sleep 2
xcrun simctl shutdown "$id"; xcrun simctl delete "$id"
cat "$logs/console.txt" | head -80
grep -q "speech through" "$logs/console.txt" && grep -q "first-run setup" "$logs/console.txt"
