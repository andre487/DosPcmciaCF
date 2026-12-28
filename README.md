# DosPcmciaCF

CFATA.SYS is an experimental read-only DOS block driver for a CompactFlash
card in a passive 16-bit PCMCIA adapter. MIT license. Requires a 386 or newer.
Use a spare card and a separate boot disk for initial testing.

## Releases

Download `CFATA.SYS` and `CFATA.SYS.sha256` from [GitHub Releases](https://github.com/andre487/DosPcmciaCF/releases).
Run `sha256sum -c CFATA.SYS.sha256` in the download directory.

To publish a release, push a tag such as `v1.0.0` on a tested commit from
`main`. GitHub Actions runs `make test` and publishes both files on success.
If the release already exists when the tag is pushed, the workflow attaches
the files without changing the release notes or replacing existing assets.

## Build and boot

On Linux with GNU make, GCC supporting -m16 and GNU binutils for i386, run
`make test`. Copy CFATA.SYS to the boot floppy. Start with a clean FreeDOS
configuration, without other socket services or upper memory managers.

```text
LASTDRIVE=Z
DEVICE=A:\CFATA.SYS
```

Insert the adapter before power-on. Remove other PC cards for initial testing.
The driver can power and reset an unmapped socket to read the card information
structure (CIS). Never swap a mounted card. Check the reported drive with DIR.
On PD6729 only, an unpowered socket with only I/O window 0 enabled can
be probed after disabling that window. A failed probe restores the mapping.
Writes return a DOS write-protection error.

## Detection and manual setup

The driver looks for the first PCI 1013:1100 (Cirrus PD6729) via PCI BIOS
and reads its I/O BAR. Without a usable PCI base it probes legacy ExCA
index ports 3E0 and 3E2. It tries sockets 0 and 1, a 4 KiB attribute
window in D000–DFFF, and a 16-port ATA window at 150 or 160.
All-FF reads are a heuristic and cannot guarantee resources are unused.
Do not run on machines with unknown devices using these ranges.

If detection fails, press M for manual setup or Enter to skip the driver.
Esc during manual input skips the driver. Reboot before trying again.
Enter each value in hex without 0x, followed by Enter. Backspace edits.
Example values only. Verify the resources on your computer before use.

| Field | Example |
| --- | --- |
| ExCA index port | F8EC |
| Socket | 1 |
| ATA I/O base | 150 |
| Free memory segment | D000 |

Use only verified addresses. The driver cannot reserve resources with a
Plug and Play manager. It does not change PCI assignments or select a new
supply voltage. Only use voltage-compatible adapters and cards.

## Scope and tests

Single-function ATA CIS with configuration index 1 and COR in the first
4 KiB, LBA28 PIO, 512-byte sectors. Mounts one FAT16/FAT32 volume,
either unpartitioned or the first supported primary MBR entry. No CardBus,
hotplug, extended partitions, GPT, DMA, or writes. No controller-specific
timing setup. Use BIOS defaults. No dependency on vendor drivers.

`make test` builds the driver and tests CIS and volume parsing on the host.
The DOS request interface was exercised in v86 with an emulated IDE disk
substituted for the socket. This does not validate PCMCIA hardware.
CompactFlash access was tested on a Fujitsu Monte Carlo.

## References

- [PD6729 data sheet](https://ardent-tool.com/datasheets/Intel_PD6729.pdf)
- [FreeDOS request packet layout](https://github.com/FDOS/kernel/blob/master/hdr/device.h)
