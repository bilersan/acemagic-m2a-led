#!/bin/sh
# Install mb-pet (script, config, units, smiley easter egg). Existing /etc/mb-pet.conf is kept.
# Requires: python3 + python3-usb, the ACEMAGIC front panel (04d9:fd01).
# Requires: root on this host must have key-based SSH access to 192.168.68.52, the
#   tensorfold host serving Prometheus metrics on its 127.0.0.1:30000/metrics
#   (mb-tensorfold.service forwards it here; edit the unit for another host/user).
# mb-pet takes over the panel from ht32-panel.service while running.
set -e
cd "$(dirname "$0")"
install -m 0755 mb-pet /usr/local/bin/mb-pet
install -m 0755 mb-panel-smiley /usr/local/bin/mb-panel-smiley
[ -f /etc/mb-pet.conf ] || install -m 0644 mb-pet.conf /etc/mb-pet.conf
install -m 0644 mb-tensorfold.service /etc/systemd/system/mb-tensorfold.service
install -m 0644 mb-pet.service /etc/systemd/system/mb-pet.service
systemctl daemon-reload
systemctl enable --now mb-tensorfold.service mb-pet.service
echo "mb-pet installed. Customize /etc/mb-pet.conf, then: systemctl restart mb-pet.service"
