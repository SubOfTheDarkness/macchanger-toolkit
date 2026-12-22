# MacChanger Toolkit

**A Linux-only desktop toolkit for MAC address management and local network diagnostics.**

Built with C++17 and Qt 6. The application uses Linux networking tools directly: iproute2, iputils and PolicyKit.

## Features

### MAC address management
- List network interfaces and inspect detailed link information.
- Display the active MAC address, permanent address (permaddr) when the driver exposes it, and alternative interface names (altname).
- Resolve the configured default interface and default MAC profiles by either the current interface name or one of its alternative names.
- When no configured default MAC exists, offer the permanent address (permaddr) as a fallback and save it only after confirmation.
- Apply a custom or locally administered unicast random MAC address through pkexec.
- Save, rename, edit and remove MAC aliases in a dedicated editor.
- Search aliases directly in the profile selector.
- Keep aliases in the existing INI configuration file.

### Network scanner
- Scan the IPv4 subnet belonging to the selected interface, using its actual address and netmask.
- Probe hosts asynchronously with bounded concurrency instead of launching a process for every address at once.
- Show scan progress and allow the scan to be cancelled.
- Read discovered IPv4/MAC mappings from the Linux neighbor table (ip neigh).
- Register new aliases or rename existing aliases directly in the results table.
- Flush the selected interface's IPv4 neighbor cache from the scanner tab (requires authentication).

The scanner limits a sweep to 4094 host addresses. Larger networks are rejected rather than scanned accidentally.

### Ping monitor
- Run multiple independent ping sessions in tabs.
- Set the target to the current default IPv4 gateway with one click.
- Track current RTT, average RTT and packet loss.
- Inspect individual graph points by hovering over them.
- Detect connection loss independently from the notification preference.
- Keep the live logger active even while its dialog is closed; reopening it shows the accumulated session history, including the last RTT.
- Write a separate raw log for each ping tab.

## Requirements

- Linux
- C++17 compiler (GCC or Clang)
- CMake 3.16+
- Qt 6: Core, Gui, Widgets and Network
- iproute2
- iputils (ping)
- PolicyKit (pkexec)
- Docker (only for release package generation)

## Build

The project version is maintained in the root `VERSION` file and is shared by CMake and package builds.

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build --parallel
./build/macchanger-toolkit
~~~

### Install locally

~~~sh
sudo cmake --install build
~~~

### Arch Linux package

The repository includes a PKGBUILD:

~~~sh
makepkg -si
~~~

### Release packages

The release pipeline uses a pinned Debian 12 Docker image and creates DEB, RPM, Arch and AppImage artifacts:

~~~sh
bash dev-tools/build-release.sh
~~~

Artifacts are written to `dist/release-v<VERSION>/`. The AppImage bundles the Qt runtime; Linux networking tools (`ip`, `ping` and `pkexec`) remain host dependencies.

## Configuration and logs

MAC aliases and default interface settings are stored in:

    ~/.config/macchanger/address_aliases.ini

Ping sessions write individual raw log files under the application's local data directory. The Settings tab provides shortcuts to open the log directory and remove old session logs.

## Notes

Changing a MAC address temporarily brings the selected interface down, applies the new address, and brings it back up. Network connectivity may be interrupted while this happens. Some drivers do not expose a permanent MAC address; in that case, permaddr is shown as unavailable.

The application targets Linux and intentionally uses Linux networking facilities rather than maintaining a Windows compatibility layer.
