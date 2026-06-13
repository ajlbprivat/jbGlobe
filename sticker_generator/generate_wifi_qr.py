import sys
import json
import qrcode
import qrcode.image.svg

def main():
	if len(sys.argv) != 2:
		print("usage: python3 create_qrcode_1.py <output_file.svg>")
		return
	output_file_name = sys.argv[1]

	qr = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_M, border=0)
	qr.add_data("WIFI:T:WPA;S:ESP32-AP;P:12345678;;")
	img = qr.make_image(image_factory=qrcode.image.svg.SvgImage)
	img.save(output_file_name)


if __name__ == '__main__':
	main()