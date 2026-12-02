#!/usr/bin/env bash
# Builds the relay, copies it to its VM and restarts it there. Restarting ends
# the sessions it's carrying. The VM's /etc/terraverse-relay.env (RELAY_SECRET=…,
# root, 0600) is made once by hand and never travels with a deploy.
set -euo pipefail
cd "$(dirname "$0")/.."
VM=terraverse-relay
WHERE=(--project axon-487515 --zone europe-west1-c)

bun run build
gcloud compute scp "${WHERE[@]}" ../../.output/relay/terraverse-relay deploy/terraverse-relay.service "$VM:/tmp/"
gcloud compute ssh "$VM" "${WHERE[@]}" --command '
	set -e
	sudo test -f /etc/terraverse-relay.env || { echo "/etc/terraverse-relay.env is missing" >&2; exit 1; }
	sudo install -D -m 755 /tmp/terraverse-relay /opt/terraverse-relay/terraverse-relay
	sudo install -m 644 /tmp/terraverse-relay.service /etc/systemd/system/
	sudo systemctl daemon-reload
	sudo systemctl enable terraverse-relay
	sudo systemctl restart terraverse-relay
	sleep 2
	sudo systemctl is-active terraverse-relay || { sudo journalctl -u terraverse-relay -n 30 --no-pager >&2; exit 1; }'
