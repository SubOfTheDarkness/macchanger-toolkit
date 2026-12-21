# [04] QUICK START

## Change a MAC address

1. Select a network interface.
2. Choose an existing alias or select [Enter Custom].
3. Use **Rand** to generate a locally administered unicast MAC, or type your own.
4. Press **Apply** and authenticate when PolicyKit prompts.

Use **Edit aliases** to maintain saved names and MAC addresses.

## Scan the local network

1. Select the interface in the MAC tab.
2. Open the Scanner tab and press **↻**.
3. Watch the progress indicator; use **Cancel scan** to stop.
4. Edit a device name in the results table and press **Save to Config**.
5. Select a row and press **MacChange** to load its MAC into the changer.

**Flush ARP** clears the selected interface's IPv4 neighbor cache and requires authentication.

## Monitor a host

1. Open a Ping tab.
2. Enter a target or press **Gateway** to use the current default IPv4 gateway.
3. Press **Start Ping**.
4. Hover over graph points for individual RTT values.
5. Open **Logger** to view the live session history. The logger continues collecting events while closed.
