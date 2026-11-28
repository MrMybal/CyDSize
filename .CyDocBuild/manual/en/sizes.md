---
id: sizes
title: Understanding sizes
description: Logical bytes, drive capacity, links and the space map.
section: Guides
parent: scanning
order: 3
previous: scanning
next: recycle-bin
revision: 4
---

## Logical size {#logical}

CyDSize measures the logical length reported by each file's directory entry. A folder's size is the sum of all regular files discovered beneath it. These are not measurements of allocated disk clusters.

The interface uses binary units: 1 KiB = 1,024 bytes, 1 MiB = 1,024 KiB and 1 GiB = 1,024 MiB. JSON and CSV store exact integer byte counts.

Compressed files can occupy less storage than their logical length. Sparse files may have a large logical size and little allocated storage. Multiple hard links to one file are counted per entry, so their data can be counted more than once. Reparse points, including cloud placeholders, are skipped and counted separately.

## Drive capacity {#capacity}

The sidebar's capacity and free-space values come from Windows volume information, captured when the application opens. They include filesystem metadata and data that may not be readable in the scan. Restart the application to refresh these capacity indicators.

The scanned total can differ from drive used space because of access errors, skipped links, filesystem bookkeeping, compression, sparse allocation, hard links and files changing during the scan. Scanning is a live traversal, not a filesystem snapshot.

## Percentages and the map {#map}

The **Percentage base** control applies to the explorer's Share column and selection details in both Tree and Folder view. Its denominator appears above the list.

- **Filtered contents** (default): with an extension or name filter, only matching regular files count. Folder sizes sum matching descendants, the size column becomes **Matching size**, and the denominator is the matching total inside the opened folder. Without a filter, it uses that folder's full total.
- **Whole folder**: uses the full scanned sizes of entries and the opened folder's full total, including files hidden by the filters.
- **Entire scan**: uses full scanned sizes and the scan root's total, wherever you navigate.

For example, if a folder contains 6 KiB of PNG files and 3 KiB of text files plus 5 KiB of other data, filtering to PNG and text gives shares of 66.7% and 33.3% with **Filtered contents**. **Whole folder** includes all 14 KiB in its denominator. Tree ancestors and their descendants overlap, so adding every visible tree row can exceed 100%. Folder view shows only immediate children.

| Base (PNG + text filter) | PNG share | Text share | Denominator |
| --- | --- | --- | --- |
| Filtered contents | 6 / 9 = 66.7% | 3 / 9 = 33.3% | 9 KiB matching files |
| Whole folder | 6 / 14 = 42.9% | 3 / 14 = 21.4% | 14 KiB including hidden types |
| Entire scan | 6 / scan total | 3 / scan total | Total at the scan root |

```diagram
{"type":"flow","title":"Choose the percentage denominator","description":"Filtering chooses the visible entries. The percentage base chooses matching bytes, all bytes in the opened folder, or all bytes at the scan root.","nodes":[{"id":"folder","label":"Opened folder: 14 KiB","x":20,"y":150},{"id":"filtered","label":"Filtered contents: 9 KiB","x":340,"y":20,"href":"doc:sizes#map"},{"id":"whole","label":"Whole folder: 14 KiB","x":340,"y":150},{"id":"scan","label":"Entire scan: root total","x":340,"y":280}],"edges":[{"from":"folder","to":"filtered"},{"from":"folder","to":"whole"},{"from":"folder","to":"scan"}]}
```

The map represents the current folder's immediate children, retaining only entries allowed by the filters. Its areas follow the sizes shown in the list; it fills its panel with those entries. Rectangles with zero bytes have no visible area. Colors distinguish entries and do not indicate whether a file is safe to remove. Every selected entry has an accent outline; its share bar uses the same selection accent. Text is placed beside bars and uses a contrasting foreground on map tiles.

The map displays up to 128 individual entries. Any remaining small entries are grouped into **Other entries**, preserving their combined area. The folder tree and CSV still contain every retained entry.

CyDSize uses ordinary directory enumeration. It does not use an NTFS MFT/USN index or promise the same whole-drive speed as specialized indexed scanners. Scan duration depends on the number of entries, storage latency and permissions.
