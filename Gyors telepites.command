#!/bin/bash
set -u
cd "$(dirname "$0")" || exit 1
printf '\nRUMBLE gyors telepito – v%s\n' "$(cat VERSION)"
printf 'Telepites elott mentsd a munkad, es zard be az Abletont es mas plugin hostokat.\n'
printf 'A regi, azonositott peldanyok torlesehez a REMOVE szot kell beirni.\n\n'
if ! command -v python3 >/dev/null 2>&1; then
  printf 'A telepiteshez Python 3 szukseges.\n'
  read -r -p 'Enter a bezarashoz...' reply
  exit 1
fi
python3 install-rumble.py
result=$?
if [ "$result" -eq 0 ]; then
  printf '\nKESZ. Inditsd ujra az Abletont; ha szukseges, vegezz plugin ujrakeresest.\n'
else
  printf '\nA telepites nem fejezodott be. A hiba fent olvashato.\n'
fi
read -r -p 'Enter a bezarashoz...' reply
exit "$result"
