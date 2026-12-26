#!/bin/bash
set -euo pipefail
# No root path argument on a Pi. For tests use an isolated extracted tree.
root=${1:-}
boot=$root/boot/firmware
src=$boot/LCD
app=$root/opt/minimidi-crossing15
units=$root/etc/systemd/system
unit=$units/mini-lcd.service
link=$units/multi-user.target.wants/mini-lcd.service
backup=$app/pre-lcd
cd "$src"
exec >"$boot/LCD-LOG.TXT" 2>&1
trap 'rc=$?; if ((rc)); then echo "STOP at line $LINENO. Check cmdline.txt and version."; fi; sync' EXIT
# Disarm before touching the player, including on an incompatible card.
args='systemd.run="/bin/bash /boot/firmware/LCD/update.sh" systemd.run_success_action=reboot systemd.run_failure_action=poweroff'
line=$(tr -d '\r' < "$boot/cmdline.txt")
[[ $line == *" $args" && $line != *$'\n'* ]]
original=${line%" $args"}
[[ $original == *root=* && $original != *systemd.run* ]]
printf '%s\n' "$original" > "$boot/lcd.tmp"
sync
mv -f "$boot/lcd.tmp" "$boot/cmdline.txt"
sync
echo "One-time boot flag removed"
restore(){
 (cd "$backup" && sha256sum -c "$src/old.sha")
 for name in crossing progress.sh; do
   cp -p "$backup/$name" "$app/$name.tmp"
   mv -f "$app/$name.tmp" "$app/$name"
 done
 rm -f "$link" "$unit" "$app/lcd"
 echo "Previous player restored"
}
if [[ -f UNDO.TXT ]]; then
 restore
 exit 0
fi
sha256sum -c new.sha
(cd "$app" && sha256sum -c "$src/old.sha")
[[ ! -e $unit && ! -e $app/lcd && ! -L $link && -d $units/multi-user.target.wants ]]
if [[ ! -d $backup ]]; then
 mkdir "$backup"
 cp -p "$app"/{crossing,progress.sh,crossing.py} "$backup/"
fi
(cd "$backup" && sha256sum -c "$src/old.sha")
sync
trap 'trap - ERR; restore; exit 1' ERR
for name in lcd crossing progress.sh mini-lcd.service; do
 dest=$app/$name
 mode=755
 case $name in
 progress.sh) mode=644 ;;
 mini-lcd.service) dest=$unit; mode=644 ;;
 esac
 install -m "$mode" "$name" "$dest.tmp"
 cmp "$name" "$dest.tmp"
 mv -f "$dest.tmp" "$dest"
done
ln -s /etc/systemd/system/mini-lcd.service "$link"
trap - ERR
echo "LCD update installed"
