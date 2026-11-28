-- Compiled into "Uninstall Nine Lives.app" by the release workflow (osacompile). Installed to /Applications by the .pkg.
-- Removes everything the installer put on the Mac. Saved presets are kept unless you choose to delete them.
set productName to "Nine Lives"
set support to POSIX path of (path to application support folder from user domain)
set presetsDir to support & "Studio 87/" & productName
display dialog "Remove " & productName & " from this Mac?" & return & return & "This deletes the plugin, the standalone app, the manual and this uninstaller." buttons {"Cancel", "Remove"} default button "Cancel" with icon caution
set keepPresets to true
tell application "System Events" to set hasPresets to (exists folder presetsDir)
if hasPresets then
	set r to display dialog "Also delete your saved presets?" & return & return & presetsDir buttons {"Keep presets", "Delete presets"} default button "Keep presets" with icon caution
	if button returned of r is "Delete presets" then set keepPresets to false
end if
set cmds to "rm -rf '/Library/Audio/Plug-Ins/VST3/Nine Lives.vst3' '/Applications/Nine Lives.app' '/Library/Application Support/Studio 87/Nine Lives' '/Applications/Uninstall Nine Lives.app'; "
set cmds to cmds & "rmdir '/Library/Application Support/Studio 87' 2>/dev/null; for p in $(pkgutil --pkgs | grep '^io.github.speakingcolors.ninelives'); do pkgutil --forget $p; done"
do shell script cmds with administrator privileges
-- standalone app settings (audio device choice only); exact file name unverified, removed if present
do shell script "rm -rf " & quoted form of (support & productName) & " " & quoted form of (POSIX path of (path to preferences folder from user domain) & productName & ".settings") & " 2>/dev/null; true"
if keepPresets is false then
	do shell script "rm -rf " & quoted form of presetsDir
	do shell script "rmdir " & quoted form of (support & "Studio 87") & " 2>/dev/null; true"
end if
set doneMsg to productName & " was removed."
if keepPresets then set doneMsg to doneMsg & return & "Your saved presets were kept."
display dialog doneMsg buttons {"OK"} default button "OK"
