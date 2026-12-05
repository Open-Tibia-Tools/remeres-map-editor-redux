#!/usr/bin/env python3
"""
Converts all .png files in the current directory into pngfiles.h and
pngfiles.cpp, embedding each image as a C byte array.
"""
import glob
import os
import re
import sys

# Only names that are valid C identifiers can become array symbols.
PNG_NAME_RE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*)\.png$", re.IGNORECASE)

HEADER_PATH = "pngfiles.h"
SOURCE_PATH = "pngfiles.cpp"
INCLUDE_GUARD = "__PNG_HEADER_FILE_H__"
BYTES_PER_LINE = 8


def render_byte_array(data):
	lines = []
	for offset in range(0, len(data), BYTES_PER_LINE):
		chunk = data[offset:offset + BYTES_PER_LINE]
		line = "  " + ", ".join(f"0x{byte:02x}" for byte in chunk)
		if offset + BYTES_PER_LINE < len(data):
			line += ","
		lines.append(line)
	return "\n".join(lines)


def main():
	with open(HEADER_PATH, "w", encoding="ascii", newline="\n") as header_file, \
			open(SOURCE_PATH, "w", encoding="ascii", newline="\n") as source_file:
		header_file.write(f"#ifndef {INCLUDE_GUARD}\n")
		header_file.write(f"#define {INCLUDE_GUARD}\n")

		# Sorting keeps the generated files stable across runs and platforms.
		for path in sorted(glob.glob("*.png")):
			filename = os.path.basename(path)
			match = PNG_NAME_RE.match(filename)
			if not match:
				print(f"Skipped file (unsuitable filename): {filename}")
				continue

			try:
				with open(path, "rb") as png_file:
					data = png_file.read()
			except OSError as exc:
				print(f"Skipped file (read error): {filename}: {exc}", file=sys.stderr)
				continue

			symbol = f"{match.group(1)}_png"
			count = len(data)
			header_file.write(f"extern unsigned char {symbol}[{count}];\n")

			# Byte values are split across lines for readability.
			source_file.write(f"/* {filename} - {count} bytes */\n")
			source_file.write(f"unsigned char {symbol}[{count}] = {{\n")
			body = render_byte_array(data)
			if body:
				source_file.write(body + "\n")
			source_file.write("};\n/* End Of File */\n")

		header_file.write(f"#endif //{INCLUDE_GUARD}\n")


if __name__ == "__main__":
	main()
