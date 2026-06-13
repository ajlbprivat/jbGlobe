from reportlab.platypus import SimpleDocTemplate, Flowable, Table, TableStyle
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.pdfgen.canvas import Canvas
from reportlab.graphics import renderPDF
from reportlab.platypus import Frame, PageTemplate

from svglib.svglib import svg2rlg

import qrcode
import qrcode.image.svg
import io


wifiqr_filepath = "assets/qr_wifi.svg"
weee_filepath = "assets/WEEE_symbol.svg"
ce_filepath = "assets/CE_symbol.svg"
logo_filepath = "assets/lamab_logo.svg"


def gen_qrcode(url):
    qr = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_L, border=0)
    qr.add_data(url)
    img = qr.make_image(image_factory=qrcode.image.svg.SvgImage)

    # convert SVG object -> bytes
    svg_buffer = io.BytesIO()
    img.save(svg_buffer)
    svg_buffer.seek(0)

    # parse SVG directly from memory
    drawing = svg2rlg(svg_buffer)

    return drawing


class QrGroup(Flowable):
    def __init__(self, url, label_text, cell_w, cell_h):
        super().__init__()

        self.cell_w = cell_w
        self.cell_h = cell_h

        # internal layout tuning
        self.padding = 2 * mm
        self.spacing = 1 * mm
        self.overlay_size = 4 * mm
        self.bottom_gap = 3 * mm  # text space

        # QR size constrained by BOTH width and height
        max_qr_w = (self.cell_w - 2 * self.padding - self.spacing) / 2
        max_qr_h = self.cell_h - 2 * self.padding - self.bottom_gap

        self.qr_size = min(max_qr_w, max_qr_h)

        self.width = self.cell_w
        self.height = self.cell_h

        self.label_text = label_text
        self.url = url

    def wrap(self, availWidth, availHeight):
        return self.width, self.height

    def draw(self):

        if self.label_text == None and self.url == None:  # empty field
            return

        c: Canvas = self.canv

        def draw_svg(drawing, x, y, size, ignore_y=False, top_edge=False):
            x0, y0, x1, y1 = drawing.getBounds()
            w = x1 - x0
            h = y1 - y0

            # drawing.translate(-x0, -y0)
            if ignore_y:
                scale = size / w
            else:
                scale = size / max(w, h)
            drawing.scale(scale, scale)
            if top_edge:
                x0, y0, x1, y1 = drawing.getBounds()
                h = y1 - y0
                y -= h

            renderPDF.draw(drawing, c, x, y)

        # layout inside cell
        total_qr_w = self.qr_size * 2 + self.spacing
        start_x = self.padding

        left_x = start_x
        right_x = start_x + self.qr_size + self.spacing

        text_y = self.padding
        qr_y = text_y + self.bottom_gap

        # ---------- QR codes ----------
        left_qr = svg2rlg(wifiqr_filepath)  # use static qr code (don't regenerate every time)
        right_qr = gen_qrcode(self.url)
        draw_svg(left_qr, left_x, qr_y, self.qr_size)
        draw_svg(right_qr, right_x, qr_y, self.qr_size)

        # ---------- overlays ----------
        def overlay(x, number):
            cx = x + self.qr_size / 2
            cy = qr_y + self.qr_size / 2

            c.setFillColorRGB(1, 1, 1)
            c.rect(
                cx - self.overlay_size / 2,
                cy - self.overlay_size / 2,
                self.overlay_size,
                self.overlay_size,
                fill=1,
                stroke=0,
            )

            c.setFillColorRGB(0, 0, 0)
            c.setFont("Helvetica-Bold", 12)
            c.drawCentredString(cx, cy - 4, str(number))

        # overlay(left_x, 1)
        # overlay(right_x, 2)

        # ---------- text ----------
        c.setFont("Helvetica", 7)
        c.drawCentredString(start_x + total_qr_w / 2, text_y, self.label_text)
        c.setFont("Helvetica-Bold", 7)
        c.drawCentredString(start_x + self.qr_size / 2, text_y, "1")
        c.drawCentredString(start_x + self.qr_size * 3 / 2 + self.spacing, text_y, "2")

        # ---------- WEEE & CE ----------
        weee_drawing = svg2rlg(weee_filepath)
        ce_drawing = svg2rlg(ce_filepath)
        symbols_x = start_x + total_qr_w + self.spacing
        draw_svg(ce_drawing, symbols_x, self.cell_h - self.padding * 2, self.cell_w - self.padding - symbols_x, ignore_y=True, top_edge=True)
        draw_svg(weee_drawing, symbols_x, self.cell_h - self.padding * 0 - self.qr_size, self.cell_w - self.padding - symbols_x, ignore_y=True)


# ---------- PDF builder ----------
def build_pdf(data_list, output="stickers.pdf"):

    cols = 5
    rows = 13

    cell_w = 38.1 * mm
    cell_h = 21.2 * mm

    page_width, page_height = A4
    table_height = rows * cell_h
    y_offset = (page_height - table_height) / 2

    frame = Frame(
        0, 0,
        A4[0], A4[1],
        leftPadding=0,
        rightPadding=0,
        topPadding=y_offset,
        bottomPadding=0
    )

    doc = SimpleDocTemplate(
        output,
        pagesize=A4,
        leftMargin=0,
        rightMargin=0,
        topMargin=0,
        bottomMargin=0,
    )

    doc.addPageTemplates([PageTemplate(id="main", frames=[frame])])

    table_data = []
    idx = 0

    for r in range(rows):
        row = []
        for col in range(cols):
            if idx < len(data_list):
                item = data_list[idx]

                row.append(
                    QrGroup(
                        item[1],
                        item[0],
                        cell_w,
                        cell_h,
                    )
                )
                idx += 1
            else:
                row.append("")
        table_data.append(row)

    table = Table(
        table_data,
        colWidths=[cell_w] * cols,
        rowHeights=[cell_h] * rows,
    )

    table.setStyle(TableStyle([
        # ("GRID", (0, 0), (-1, -1), 0.5, (0, 0, 0)),  # uncomment for grid lines
        ("LEFTPADDING", (0, 0), (-1, -1), 0),
        ("RIGHTPADDING", (0, 0), (-1, -1), 0),
        ("TOPPADDING", (0, 0), (-1, -1), 0),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 0),
    ]))

    table.hAlign = "CENTER"
    table.vAlign = "MIDDLE"

    doc.build([table])


if __name__ == '__main__':
    # ---------- example data ----------
    data = [
        ("0005-A", "http://192.168.4.1/?mode=1&mqtt_server=e5a47d1860c84a0bbc7a1a0e6af7c291.s1.eu.hivemq.cloud&mqtt_port=8883&user=donz-6c7p-as7a&mqtt_pass=Ssmr-nwz4-xf2w&role=A&"),
        (None, None),
        ("0005-B", "http://192.168.4.1/?mode=1&mqtt_server=e5a47d1860c84a0bbc7a1a0e6af7c291.s1.eu.hivemq.cloud&mqtt_port=8883&user=donz-6c7p-as7a&mqtt_pass=Ssmr-nwz4-xf2w&role=A&"),
        ("0006-A", "http://192.168.4.1/?mode=1&mqtt_server=e5a47d1860c84a0bbc7a1a0e6af7c291.s1.eu.hivemq.cloud&mqtt_port=8883&user=donz-6c7p-as7a&mqtt_pass=Ssmr-nwz4-xf2w&role=A&"),
        ("0006-B", "http://192.168.4.1/?mode=1&mqtt_server=e5a47d1860c84a0bbc7a1a0e6af7c291.s1.eu.hivemq.cloud&mqtt_port=8883&user=donz-6c7p-as7a&mqtt_pass=Ssmr-nwz4-xf2w&role=A&"),
        ("0007-A", "http://192.168.4.1/?mode=1&mqtt_server=e5a47d1860c84a0bbc7a1a0e6af7c291.s1.eu.hivemq.cloud&mqtt_port=8883&user=donz-6c7p-as7a&mqtt_pass=Ssmr-nwz4-xf2w&role=A&"),
        ("0007-B", "http://192.168.4.1/?mode=1&mqtt_server=e5a47d1860c84a0bbc7a1a0e6af7c291.s1.eu.hivemq.cloud&mqtt_port=8883&user=donz-6c7p-as7a&mqtt_pass=Ssmr-nwz4-xf2w&role=A&")
    ]

    build_pdf(data)