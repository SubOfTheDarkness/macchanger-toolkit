# [01] MAC ADDRESS MANAGEMENT

The MAC changer operates on Linux network interfaces through iproute2 and PolicyKit.

## Applying a MAC address

1. Select the network interface.
2. Select a saved alias or choose [Enter Custom].
3. Enter a MAC address or generate a random locally administered unicast address.
4. Confirm the change and authenticate through the PolicyKit prompt.

The operation runs asynchronously, so the main window remains responsive. It performs the following sequence:

1. Bring the interface down.
2. Set the new MAC address.
3. Bring the interface back up.

The privileged operation has a timeout and reports command output when it fails. If setting the address fails after the interface was brought down, the script still attempts to bring the interface back up.

## Aliases

Use **Edit aliases** to add, rename, edit or remove saved MAC aliases. The profile selector supports case-insensitive substring search. The scanner can also register a new alias or rename the alias associated with a discovered device.

Aliases are stored in ~/.config/macchanger/address_aliases.ini.

## Interface details

The interface panel displays:
- **Current MAC** — the active link-layer address.
- **Permanent MAC (permaddr)** — shown only when the kernel/driver exposes it.
- **Alternative names (altname)** — additional Linux interface names assigned to the link.

A missing permanent address does not necessarily indicate an error; some drivers and virtual interfaces do not provide one.

## Random MAC addresses

Generated addresses are locally administered and unicast. The first octet is chosen so that the local-administration bit is set and the multicast bit is clear.
