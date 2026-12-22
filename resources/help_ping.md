# [03] PING MONITOR

Each ping tab runs an independent ping process and keeps its own graph, statistics and raw log file.

## Target and gateway

Enter an IPv4 address or host name. The **Gateway** button reads the current default IPv4 route and places its gateway address in the target field.

## Measurements

The tab displays the latest RTT, average RTT and number of lost packets. The graph keeps a rolling window of the latest 60 results. Successful replies are shown in cyan; missing replies are shown in red. Hover over a point to inspect its RTT or see that the packet was lost.

The ping process uses the C locale so its RTT output can be parsed consistently regardless of the desktop language.

## Connection-loss detection

A timer detects when no reply has arrived for five seconds. This monitoring continues even when tray notifications are disabled; the notification switch only controls whether an alert is sent.

## Live logger and raw logs

The session logger collects events and aggregates successful replies in the background. It remains active when its dialog is closed. Open it again to see the accumulated session history, including the last RTT and the rolling packet statistics.

Each ping tab also writes a raw timestamped log file. The logger dialog can open that file in the default text viewer.
