import hashlib, re, shutil, struct, subprocess, sys

def convert(workspace, generated, provenance, tinyuf2=True):
    """Wrap the ESP flash image, using its runner's physical flash address."""
    runners = (generated/'runners.yaml').read_text()
    addresses = re.findall(r'--esp-app-address=(0x[0-9a-fA-F]+|[0-9]+)\b', runners)
    if len(addresses) != 1:
        raise SystemExit('ESP32-S3 UF2 requires one explicit runner flash address')
    address = int(addresses[0], 0)
    if tinyuf2:
        config = (generated/'.config').read_text().splitlines()
        if ('CONFIG_LAB_ESP32S3_TINYUF2=y' not in config
                or 'CONFIG_ESP_SIMPLE_BOOT=y' in config
                or 'CONFIG_BOOTLOADER_MCUBOOT=y' in config or address != 0x10000):
            raise SystemExit('TinyUF2 requires an ota_0 application at 0x10000')
        image = (generated/'zmk.bin').read_bytes()
        if (len(image) < 288 or len(image) > 0x200000 or image[0] != 0xe9
                or image[23] != 1 or struct.unpack_from('<I', image, 32)[0] != 0xabcd5432
                or struct.unpack_from('<I', image, 24)[0] & 0xffff != 0x20
                or hashlib.sha256(image[:-32]).digest() != image[-32:]):
            raise SystemExit('Invalid TinyUF2 application: descriptor, size, mapping or digest')
        # IDF maps only the last segment in each flash address space. The app
        # also expects one contiguous region, including iterable-section gaps.
        offset = 24
        mapped = {'drom': 0, 'irom': 0}
        if not 1 <= image[1] <= 16:
            raise SystemExit('Invalid TinyUF2 segment count')
        for _ in range(image[1]):
            if offset + 8 > len(image) - 32:
                raise SystemExit('Invalid TinyUF2 segment table')
            vaddr, size = struct.unpack_from('<II', image, offset)
            offset += 8
            if not size or size & 3 or offset + size > len(image) - 32:
                raise SystemExit('Invalid TinyUF2 segment bounds')
            region = ('drom' if 0x3c000000 <= vaddr < 0x3e000000 else
                      'irom' if 0x42000000 <= vaddr < 0x44000000 else None)
            if region:
                mapped[region] += 1
                if vaddr & 0xffff != offset & 0xffff:
                    raise SystemExit('Invalid TinyUF2 flash segment alignment')
            offset += size
        if mapped != {'drom': 1, 'irom': 1}:
            raise SystemExit('TinyUF2 requires exactly one DROM and one IROM segment')
    for name in ('uf2conv.py', 'uf2families.json'):
        shutil.copy2(workspace/'zephyr/scripts/build'/name, provenance/name)
    subprocess.run([sys.executable, str(provenance/'uf2conv.py'), '-c',
         '-b', '0x0' if tinyuf2 else hex(address), '-f', 'ESP32S3',
         str(generated/'zmk.bin'), '-o', str(generated/'zmk.uf2')], check=True)
    # The converter is a build tool, not a build product; it ships with Zephyr
    # and is reproducible from the pinned tree, so it does not belong in the
    # archive of a specific firmware image.
