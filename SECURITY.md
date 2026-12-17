# Security

## Design

- The web interface, the API and the update page are protected by HTTP basic auth (user
  `admin`). **Set an admin password**: without one, anyone in your network can change settings
  or install firmware. The web interface warns while none is set.
- Basic auth over plain HTTP is readable by anyone who can watch your network traffic. Use the
  device only in a network you trust, and don't expose it to the internet.
- Secrets (Wi-Fi password, admin password, Home Assistant token) are stored on the device and are
  never returned by the API.
- All outgoing HTTPS connections verify the server certificate against trust anchors compiled
  into the firmware (`src/net/`). Home Assistant is reached over plain HTTP in the local network.
- Use a Home Assistant token of a user without admin rights.

## Secrets in the repository

`include/secrets.h` holds build-time defaults and is ignored by git. Never commit it.
`scripts/release-check.sh` checks the files git would publish for secrets from that file and for
other suspicious content; run it before every push.

## Reporting a vulnerability

Please report security issues privately through the repository's security advisory feature
instead of a public issue. Include the firmware version (`/api/status`) and steps to reproduce.
