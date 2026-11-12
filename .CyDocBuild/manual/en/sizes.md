---
id: sizes
title: Understanding sizes
description: Logical bytes, drive capacity, links and the space map.
section: Guides
order: 2
revision: 2
---

## Logical size {#logical}

CyDSize measures the logical length reported by each file's directory entry. A folder's size is the sum of all regular files discovered beneath it. These are not measurements of allocated disk clusters.

The interface uses binary units: 1 KiB = 1,024 bytes, 1 MiB = 1,024 KiB and 1 GiB = 1,024 MiB. JSON and CSV store exact integer byte counts.

Compressed files can occupy less storage than their logical length. Sparse files may have a large logical size and little allocated storage. Multiple hard links to one file are counted per entry, so their data can be counted more than once. Reparse points, including cloud placeholders, are skipped and counted separately.

## Drive capacity {#capacity}

The sidebar's capacity and free-space values come from Windows volume information, captured when the application opens. They include filesystem metadata and data that may not be readable in the scan. Restart the application to refresh these capacity indicators.

The scanned total can differ from drive used space because of access errors, skipped links, filesystem bookkeeping, compression, sparse allocation, hard links and files changing during the scan. Scanning is a live traversal, not a filesystem snapshot.

## Percentages and the map {#map}

The **Share** column is relative to the current exploration folder. In **Folder view**, opening a folder recalculates each child's share of that folder, including the selection details. In Tree, selection details compare an item to the entire scan. Filtering does not change the folder total used as the denominator. The map represents the current folder's immediate children. Rectangles with zero bytes have no visible area. Colors distinguish entries and do not indicate whether a file is safe to remove.

The map displays up to 128 individual entries. Any remaining small entries are grouped into **Other entries**, preserving their combined area. The folder tree and CSV still contain every retained entry.

CyDSize uses ordinary directory enumeration. It does not use an NTFS MFT/USN index or promise the same whole-drive speed as specialized indexed scanners. Scan duration depends on the number of entries, storage latency and permissions.
