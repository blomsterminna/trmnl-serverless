#!/bin/bash
# SPEC-0004/0005 provisioning of the trmnl-serverless device over USB serial. macOS, run by the device owner only.
#
# Reads each value from the macOS Keychain (generic password, account "trmnl", service "trmnl-<key>")
# and sends it to the device: ERASE_ALL first (erases the whole old NVS region), then PROVISION_BEGIN,
# the key=value lines, PROVISION_END. Prints only "<key> OK|ERR_<reason>|SKIP|MISSING". Values are
# never printed, echoed or written to a file, and never appear on a command line (printf is a shell
# builtin; decoding uses pipes and variables only).
#
# child3_name (SPEC-0006) is optional: the third child, whose box is fed only by the family calendar.
# The "people" list (birthdays and name days) is read from a file, one entry per line:
#   MMDD;name;year;fiMMDD;svMMDD[;kind]   (date and year fields may be empty; blank lines and # lines ignored)
# kind is empty or B for a birthday (default) or A for an anniversary (needs MMDD, no name-day dates).
# It is validated first, before the device is touched, and sent last in 64-byte pieces. The script prints
# only "people OK <count>" or "people ERR_LINE <number> <rule>" - never a name or a date.
#
# Usage: tools/provision.sh /dev/cu.usbmodemXXXX [people-file]    (default ~/trmnl-private/people.txt)
#        tools/provision.sh --selftest      (decoder and people checks; touches neither the Keychain, a file
#                                            nor the port)
# The device listens after boot (5 s, or 120 s when nothing is stored yet or D1 is held at boot) and
# says "prov: window open" once per second. If the port open did not reset the board, press RESET
# on it while the script is waiting.
set -u
umask 077
export LC_ALL=C   # byte semantics: [0-9a-f] and string lengths mean bytes, not locale characters

# macOS "security ... -w" prints a value as lowercase hex when it holds non-ASCII bytes (for example
# an o-umlaut). Decode it back when, and only when, it is unambiguous enough:
#   non-empty, even length, only [0-9a-f]; at least one decoded byte >= 0x80; the decoded bytes are
#   valid UTF-8 and survive a round trip (no NUL byte, no stripped trailing newline).
# Otherwise the value is returned unchanged. Pipes and variables only, never a file, never printed.
decode_value() {
  local v="$1" dec back
  case "$v" in
    ''|*[!0-9a-f]*) printf '%s' "$v"; return 0 ;;
  esac
  if [ $(( ${#v} % 2 )) -ne 0 ]; then printf '%s' "$v"; return 0; fi
  # Every byte below 0x80 (first hex digit 0-7): plain ASCII that merely looks like hex.
  if [[ "$v" =~ ^([0-7][0-9a-f])*$ ]]; then printf '%s' "$v"; return 0; fi
  dec=$(printf '%s' "$v" | xxd -r -p 2>/dev/null) || { printf '%s' "$v"; return 0; }
  back=$(printf '%s' "$dec" | xxd -p | tr -d '\n')
  if [ "$back" != "$v" ]; then printf '%s' "$v"; return 0; fi
  if ! printf '%s' "$dec" | iconv -f UTF-8 -t UTF-8 >/dev/null 2>&1; then printf '%s' "$v"; return 0; fi
  printf '%s' "$dec"
}

# ---- people list validation (mirrors the firmware rules; never prints content) ----
# Sets PEOPLE_RULE to the name of the first broken rule and returns 1, or returns 0.
PEOPLE_RULE=""
valid_md() {  # "" or MMDD with a real calendar day (29 February allowed)
  local s="$1" m d
  [ -z "$s" ] && return 0
  [[ "$s" =~ ^(0[1-9]|1[0-2])(0[1-9]|[12][0-9]|3[01])$ ]] || return 1
  m="${s:0:2}"; d="${s:2:2}"
  case "$m" in
    02) [ "$((10#$d))" -le 29 ] || return 1 ;;
    04|06|09|11) [ "$((10#$d))" -le 30 ] || return 1 ;;
  esac
  return 0
}
validate_people_entry() {
  local line="$1" semis rest bmd name year fi sv kind=""
  PEOPLE_RULE=""
  semis="${line//[^;]/}"
  if [ "${#semis}" -ne 4 ] && [ "${#semis}" -ne 5 ]; then PEOPLE_RULE="FIELDS"; return 1; fi
  bmd="${line%%;*}"; rest="${line#*;}"
  name="${rest%%;*}"; rest="${rest#*;}"
  year="${rest%%;*}"; rest="${rest#*;}"
  fi="${rest%%;*}"; rest="${rest#*;}"
  if [ "${#semis}" -eq 5 ]; then sv="${rest%%;*}"; kind="${rest#*;}"; else sv="$rest"; fi
  case "$kind" in ''|B|A) ;; *) PEOPLE_RULE="KIND"; return 1 ;; esac   # empty or B = birthday, A = anniversary
  if [ "${#name}" -lt 1 ] || [ "${#name}" -gt 32 ]; then PEOPLE_RULE="NAME"; return 1; fi
  case "$name" in *'|'*) PEOPLE_RULE="NAME"; return 1 ;; esac
  if [[ "$name" == *[[:cntrl:]]* ]]; then PEOPLE_RULE="NAME"; return 1; fi
  if ! printf '%s' "$name" | iconv -f UTF-8 -t ISO-8859-1 >/dev/null 2>&1; then PEOPLE_RULE="CHARSET"; return 1; fi
  valid_md "$bmd" && valid_md "$fi" && valid_md "$sv" || { PEOPLE_RULE="DATE"; return 1; }
  if [ -n "$year" ] && ! [[ "$year" =~ ^(19|20)[0-9][0-9]$ ]]; then PEOPLE_RULE="YEAR"; return 1; fi
  if [ -z "$bmd$fi$sv" ]; then PEOPLE_RULE="NODATE"; return 1; fi
  # An anniversary needs its date and has no name days.
  if [ "$kind" = "A" ] && { [ -z "$bmd" ] || [ -n "$fi" ] || [ -n "$sv" ]; }; then PEOPLE_RULE="KIND"; return 1; fi
  return 0
}

if [ "${1:-}" = "--selftest" ]; then
  ok=1
  [ "$(decode_value 4275642066c3b67273)" = "$(printf 'Bud f\303\266rs')" ] || ok=0   # the fixed sample
  [ "$(decode_value 4e616e75)" = "4e616e75" ] || ok=0                                    # ASCII that looks like hex
  [ "$(decode_value c3b)" = "c3b" ] || ok=0                                              # odd length
  [ "$(decode_value deadbeef)" = "deadbeef" ] || ok=0                                    # not valid UTF-8
  [ "$(decode_value Bud)" = "Bud" ] || ok=0                                            # not hex at all
  # people validation: synthetic vectors only
  pv() { validate_people_entry "$1"; echo "$?:$PEOPLE_RULE"; }
  [ "$(pv '0321;Zane;1962;0517;0517')" = "0:" ] || ok=0
  [ "$(pv '0321;Zane;;;')" = "0:" ] || ok=0
  [ "$(pv ';Robin;;0612;')" = "0:" ] || ok=0
  [ "$(pv '0229;Zed;2000;;')" = "0:" ] || ok=0
  [ "$(pv "0101;$(printf 'Fr\303\245n');;;")" = "0:" ] || ok=0                        # Latin-1 name
  [ "$(pv '0101;A;;')" = "1:FIELDS" ] || ok=0
  [ "$(pv '0321;Zane;1962;0517;0517;')" = "0:" ] || ok=0                                   # six fields, empty kind
  [ "$(pv '0321;Zane;1962;0517;0517;B')" = "0:" ] || ok=0
  [ "$(pv "0814;$(printf 'Br\303\266llopsdag');2013;;;A")" = "0:" ] || ok=0                  # anniversary
  [ "$(pv '1108;Veronica;;;;A')" = "0:" ] || ok=0                                          # year optional
  [ "$(pv '0814;Veronica;2013;;;a')" = "1:KIND" ] || ok=0                                  # lower case
  [ "$(pv '0814;Veronica;2013;;;X')" = "1:KIND" ] || ok=0
  [ "$(pv '0814;Veronica;2013;;;BA')" = "1:KIND" ] || ok=0
  [ "$(pv '0814;Veronica;2013;0719;;A')" = "1:KIND" ] || ok=0                              # A with a fi date
  [ "$(pv '0814;Veronica;2013;;0719;A')" = "1:KIND" ] || ok=0                              # A with an sv date
  [ "$(pv ';Veronica;2013;;;A')" = "1:NODATE" ] || ok=0                                    # A without a date
  [ "$(pv ';Veronica;2013;0719;;A')" = "1:KIND" ] || ok=0
  [ "$(pv '0101;A;;;;;')" = "1:FIELDS" ] || ok=0                                           # seven fields
  [ "$(pv '1301;A;;;')" = "1:DATE" ] || ok=0
  [ "$(pv '0230;A;;;')" = "1:DATE" ] || ok=0
  [ "$(pv '0431;A;;;')" = "1:DATE" ] || ok=0
  [ "$(pv '0132;A;;;')" = "1:DATE" ] || ok=0
  [ "$(pv '101;A;;;')" = "1:DATE" ] || ok=0
  [ "$(pv '0101;A;1899;;')" = "1:YEAR" ] || ok=0
  [ "$(pv '0101;A;2100;;')" = "1:YEAR" ] || ok=0
  [ "$(pv '0101;A;99;;')" = "1:YEAR" ] || ok=0
  [ "$(pv '0101;;;;')" = "1:NAME" ] || ok=0
  [ "$(pv '0101;Aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa;;;')" = "1:NAME" ] || ok=0              # 33 bytes
  [ "$(pv '0101;Aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa;;;')" = "0:" ] || ok=0                    # 32 bytes
  [ "$(pv ';A;;;')" = "1:NODATE" ] || ok=0
  [ "$(pv "0101;$(printf '\342\202\254');;;")" = "1:CHARSET" ] || ok=0                    # euro sign
  [ "$(pv "0101;$(printf 'A\tB');;;")" = "1:NAME" ] || ok=0                                # control character
  if [ "$ok" = 1 ]; then echo "selftest OK"; exit 0; fi
  echo "selftest FAIL"
  exit 1
fi

PORT="${1:-}"
PEOPLE_FILE="${2:-}"
PEOPLE_EXPLICIT=1
if [ -z "$PEOPLE_FILE" ]; then PEOPLE_FILE="$HOME/trmnl-private/people.txt"; PEOPLE_EXPLICIT=0; fi
if [ -z "$PORT" ] || [ ! -c "$PORT" ]; then
  echo "usage: tools/provision.sh /dev/cu.usbmodemXXXX [people-file] | --selftest" >&2
  exit 2
fi

# Reads and validates the people file BEFORE the device is touched. Prints only status lines.
PEOPLE_VALUE=""
PEOPLE_COUNT=0
load_people() {
  local n=0 line
  if [ ! -f "$PEOPLE_FILE" ]; then
    if [ "$PEOPLE_EXPLICIT" = 1 ]; then echo "people MISSING"; return 1; fi
    echo "people SKIP"
    return 0
  fi
  case "$(stat -f %Lp "$PEOPLE_FILE" 2>/dev/null)" in
    *[1-7][0-7]|*[1-7]) echo "people WARN file is readable by others (chmod 600)" ;;
  esac
  while IFS= read -r line || [ -n "$line" ]; do
    n=$((n + 1))
    line="${line%$'\r'}"
    case "$line" in ''|'#'*) continue ;; esac
    if ! validate_people_entry "$line"; then echo "people ERR_LINE $n $PEOPLE_RULE"; PEOPLE_VALUE=""; return 1; fi
    PEOPLE_VALUE="${PEOPLE_VALUE:+$PEOPLE_VALUE|}$line"
    PEOPLE_COUNT=$((PEOPLE_COUNT + 1))
  done < "$PEOPLE_FILE"
  if [ "$PEOPLE_COUNT" -eq 0 ]; then echo "people SKIP"; return 0; fi
  if [ "${#PEOPLE_VALUE}" -gt 1500 ]; then echo "people ERR_LENGTH"; PEOPLE_VALUE=""; return 1; fi
  echo "people OK $PEOPLE_COUNT"
  return 0
}
load_people || exit 1

KEYS="wifi_ssid wifi_pass lat lon wilma1_url wilma1_name wilma2_url wilma2_name family_url pet_text child3_name"
REQUIRED=" wifi_ssid lat lon "   # wifi_pass may be empty (open network); the rest is optional

stty -f "$PORT" 115200 raw -echo || exit 2
exec 3<>"$PORT" || exit 2
trap 'unset val PEOPLE_VALUE; exec 3>&-' EXIT

# Reads device lines until one is a status reply (OK, READY, DONE, ERR_*) or $1 seconds pass.
# Anything else the device prints (including the repeated window notice) is discarded, not shown.
wait_reply() {
  local limit="$1" i=0 line=""
  while [ "$i" -lt "$limit" ]; do
    if IFS= read -r -t 1 line <&3; then
      line="${line%$'\r'}"
      case "$line" in
        OK|READY|DONE|ERR_*) printf '%s' "$line"; return 0 ;;
      esac
    else
      i=$((i + 1))
    fi
  done
  printf 'TIMEOUT'
  return 1
}

wait_window() {
  local i=0 line=""
  while [ "$i" -lt 20 ]; do
    if IFS= read -r -t 1 line <&3; then
      line="${line%$'\r'}"
      [ "$line" = "prov: window open" ] && return 0
    else
      i=$((i + 1))
    fi
  done
  return 1
}

fail=0

echo "waiting for the device (press RESET if nothing happens) ..."
if ! wait_window; then
  echo "ERR: no provisioning window seen" >&2
  exit 1
fi

printf 'ERASE_ALL\n' >&3
r=$(wait_reply 10)
echo "ERASE_ALL $r"
[ "$r" = "OK" ] || exit 1

printf 'PROVISION_BEGIN\n' >&3
r=$(wait_reply 5)
echo "PROVISION_BEGIN $r"
[ "$r" = "READY" ] || exit 1

for key in $KEYS; do
  val=""
  if ! val=$(security find-generic-password -a trmnl -s "trmnl-$key" -w 2>/dev/null); then val=""; fi
  if [ -n "$val" ]; then val=$(decode_value "$val"); fi
  case "$val" in
    *$'\n'*|*$'\r'*) printf '%-12s ERR_NEWLINE\n' "$key"; fail=1; val=""; continue ;;
  esac
  if [ -z "$val" ]; then
    case "$REQUIRED" in
      *" $key "*) printf '%-12s MISSING\n' "$key"; fail=1 ;;
      *)          printf '%-12s SKIP\n' "$key" ;;
    esac
    continue
  fi
  printf '%s=%s\n' "$key" "$val" >&3
  val=""
  r=$(wait_reply 5)
  printf '%-12s %s\n' "$key" "$r"
  [ "$r" = "OK" ] || fail=1
done

# people: one long line, sent in 64-byte pieces so the USB receive buffer is never overrun.
if [ -n "$PEOPLE_VALUE" ]; then
  payload="people=$PEOPLE_VALUE"
  i=0
  while [ "$i" -lt "${#payload}" ]; do
    printf '%s' "${payload:$i:64}" >&3
    i=$((i + 64))
    sleep 0.02
  done
  printf '\n' >&3
  payload=""
  r=$(wait_reply 5)
  printf '%-12s %s\n' "people" "$r"
  [ "$r" = "OK" ] || fail=1
fi

printf 'PROVISION_END\n' >&3
r=$(wait_reply 5)
echo "PROVISION_END $r"
[ "$r" = "DONE" ] || fail=1

exit "$fail"
