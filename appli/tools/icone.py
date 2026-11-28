"""Icône provisoire : un petit écran LED noir avec un coeur en gros pixels. Dessinée par script, à n'importe quelle taille."""
from PIL import Image, ImageDraw
COEUR = ["..##..##..", ".########.", "##########", "##########", ".########.", "..######..", "...####...", "....##...."]
def icone(taille, fond=True, marge=0.0):
    """fond=False : fond transparent (premier plan de l'icône adaptative). marge : part de bord laissée vide (0..0.3)."""
    im = Image.new("RGBA", (taille, taille), (7, 7, 15, 255) if fond else (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    m = int(taille * marge); zone = taille - 2 * m
    ecran = zone * 0.84; x0 = m + (zone - ecran) / 2; y0 = x0
    d.rounded_rectangle([x0, y0, x0 + ecran, y0 + ecran], radius=ecran * 0.08, fill=(18, 18, 31, 255), outline=(70, 70, 127, 255), width=max(1, taille // 64))
    cell = ecran * 0.9 / 10; ox = x0 + ecran * 0.05; oy = y0 + (ecran - cell * 8) / 2
    for r, ligne in enumerate(COEUR):
        for c, ch in enumerate(ligne):
            if ch == "#":
                t = r / 7
                col = (255, int(60 + 120 * t * 0), int(107 - 40 * t), 255)
                d.rectangle([ox + c * cell + cell * 0.08, oy + r * cell + cell * 0.08, ox + (c + 1) * cell - cell * 0.08, oy + (r + 1) * cell - cell * 0.08], fill=col)
    return im
