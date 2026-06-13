from lib.credential_generator import generate_batch
from lib.credential_generator import get_batch
from lib.pdf_generator import build_pdf

from urllib.parse import urlencode
import sys


# standard: create one page, generate new credentials
# -p <n_pages>: number of pages, generate new credentials
# -e <start_id> <end_id> [<offset>]: use existing from credentials.txt

cells_per_page = 65

base_url = "http://192.168.4.1/"
url_base_args = {
	"mode": "1",
	"mqtt_server": "e5a47d1860c84a0bbc7a1a0e6af7c291.s1.eu.hivemq.cloud",
	"mqtt_port": 8883
}


def main():
	# ----- handle cmd line args -----
	args = sys.argv
	offset = 0

	# no args: generate 1 page
	if len(args) == 1:
		credentials = generate_batch(cells_per_page // 2)

	# -p: generate n pages
	elif len(args) == 3 and args[1] == "-p":
		try:
			n_pages = int(args[2])
		except ValueError as e:
			print(f"ERROR: arg conversion failed: {e}")
			return
		credentials = generate_batch(n_pages * cells_per_page // 2)

	# -e: use existing credentials
	elif (len(args) == 4 or len(args) == 5) and args[1] == "-e":
		try:
			start_id = int(args[2])
			end_id = int(args[3])
		except ValueError as e:
			print(f"ERROR: arg conversion failed: {e}")
			return
		if len(args) == 5:
			try:
				offset = int(args[4])
				if offset > cells_per_page - 1:
					print(f"ERROR: offset cannot be greater than {cells_per_page - 1} as that would result in an empty page")
					return
			except ValueError as e:
				print(f"ERROR: arg conversion failed: {e}")
				return
		credentials = get_batch(start_id, end_id)

	else:
		print("usage:\npython3 create_credentials_page.py\npython3 create_credentials_page.py -p <number of pages>\npython3 create_credentials_page.py -e <start_id> <end_id> [<offset>]")
		return

	# ----- generate cell data -----
	cell_data = []
	for i in range(offset):
		cell_data.append((None, None))
	for single_credential in credentials:

		idx, user, mqtt_pass = single_credential

		for role in ["A", "B"]:
			text = f"{idx:04d}-{role}"
			url_extra_args = {"user": user, "mqtt_pass": mqtt_pass, "role": role}
			url_all_args = {**url_base_args, **url_extra_args}
			url = f"{base_url}?{urlencode(url_all_args)}"
			cell_data.append((text, url))

	# ----- build pdf(s) -----
	for i in range(0, len(cell_data), cells_per_page):
		page_data = cell_data[i:i+cells_per_page]
		# get name
		first_id = "xxxx"
		for cell in page_data:
			if cell[0] is not None:
				first_id = cell[0][:4]
				break
		last_id = page_data[-1][0][:4]
		page_name = f"stickers/stickers_{first_id}-{last_id}.pdf"
		build_pdf(page_data, output=page_name)


if __name__ == '__main__':
	main()