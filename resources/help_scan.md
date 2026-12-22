# [02] NETWORK SCANNER

The scanner discovers IPv4 neighbors on the currently selected network interface.

## Scan behavior

1. Select the interface in the MAC tab.
2. Open the Scanner tab and press the refresh button.
3. The scanner reads the interface's IPv4 address and netmask.
4. It probes the calculated subnet asynchronously, with at most 24 ping processes running at once.
5. It reads the interface-specific neighbor table using ip -4 neigh show dev <interface>.

The scanner does not assume every network is /24. It uses the actual netmask and excludes the selected interface's own address. Subnets with more than 4094 host addresses are rejected. Scan progress is displayed, and **Cancel scan** stops the active probes.

Only valid IPv4/MAC entries belonging to the scanned subnet are displayed. Entries without a valid link-layer address, including incomplete neighbor records, are ignored.

## Alias registration and editing

The **Name** column is editable. Enter a name and press **Save to Config** to create an alias. Existing aliases can be renamed in the same table; the editor updates the original alias rather than creating a duplicate.

Use **MacChange** to load the selected row's alias or MAC address into the MAC changer tab.

## ARP / neighbor cache

**Flush ARP** removes IPv4 neighbor entries for the selected interface using ip -4 neigh flush dev <interface>. This requires authentication. A new scan repopulates the neighbor table as hosts respond.
