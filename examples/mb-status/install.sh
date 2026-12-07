#!/bin/sh
# Install mb-status (script, config, units). Existing /etc/mb-status.conf is kept.
# Requires: acec (this repo) and ht32panelctl (ananthb/ht32-panel) installed.
set -e
cd "$(dirname "$0")"
install -m 0755 mb-status /usr/local/sbin/mb-status
[ -f /etc/mb-status.conf ] || install -m 0644 mb-status.conf /etc/mb-status.conf
install -m 0644 mb-status.service /etc/systemd/system/mb-status.service
install -m 0644 mb-status.timer /etc/systemd/system/mb-status.timer
systemctl daemon-reload
systemctl enable --now mb-status.timer
echo "mb-status installed. Customize /etc/mb-status.conf, then: systemctl restart mb-status.service"
