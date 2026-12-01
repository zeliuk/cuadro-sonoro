"""Download and normalize station logos for the ESP32 display."""
import ipaddress
import io
import socket
import base64
import re
import time
from urllib.error import HTTPError, URLError
from urllib.parse import quote, urlparse
from urllib.request import HTTPRedirectHandler, Request, build_opener

MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_SOURCE_DIMENSION = 4096
MAX_SOURCE_PIXELS = 4_194_304
CANVAS_SIZE = 480
BACKGROUND = (238, 229, 218, 255)
SVG_EXTERNAL_REFERENCE = re.compile(r'url\(\s*["\']?(?!#)', re.IGNORECASE)


class StationLogoError(ValueError):
    """A station logo could not be safely fetched or decoded."""


def _validate_public_https_url(url):
    parsed = urlparse(url or '')
    if parsed.scheme != 'https' or not parsed.hostname or parsed.username or parsed.password:
        raise StationLogoError('URL del logo no válida')
    try:
        addresses = socket.getaddrinfo(parsed.hostname, parsed.port or 443, type=socket.SOCK_STREAM)
    except (OSError, ValueError):
        raise StationLogoError('No se pudo resolver el host del logo') from None
    if not addresses or any(not ipaddress.ip_address(item[4][0]).is_global for item in addresses):
        raise StationLogoError('El logo apunta a un destino de red no público')


class _SafeRedirect(HTTPRedirectHandler):
    def __init__(self):
        super().__init__()
        self.redirects = 0

    def redirect_request(self, request, fp, code, message, headers, new_url):
        self.redirects += 1
        if self.redirects > 3:
            raise StationLogoError('El logo excede el límite de redirecciones')
        _validate_public_https_url(new_url)
        return super().redirect_request(request, fp, code, message, headers, new_url)


def _download(url):
    request = Request(url, headers={
        'User-Agent': 'CuadroSonoro/0.1 (station logo normalizer)',
        'Accept': 'image/*',
    })
    for attempt in range(2):
        try:
            _validate_public_https_url(url)
            with build_opener(_SafeRedirect()).open(request, timeout=12) as response:
                _validate_public_https_url(response.geturl())
                content_length = response.headers.get('Content-Length')
                if content_length and content_length.isdigit() and int(content_length) > MAX_SOURCE_BYTES:
                    raise StationLogoError('El logo supera el tamaño permitido')
                chunks = bytearray()
                while len(chunks) <= MAX_SOURCE_BYTES:
                    chunk = response.read(min(32 * 1024, MAX_SOURCE_BYTES + 1 - len(chunks)))
                    if not chunk:
                        break
                    chunks.extend(chunk)
                if not chunks or len(chunks) > MAX_SOURCE_BYTES:
                    raise StationLogoError('El logo está vacío o supera el tamaño permitido')
                return bytes(chunks)
        except StationLogoError as exc:
            if attempt == 0 and str(exc) == 'No se pudo resolver el host del logo':
                time.sleep(0.25)
                continue
            raise
        except HTTPError as exc:
            if attempt == 0 and (exc.code == 429 or 500 <= exc.code <= 599):
                time.sleep(0.25)
                continue
            raise StationLogoError(f'El servidor del logo respondió HTTP {exc.code}') from None
        except (OSError, URLError, TimeoutError, ValueError):
            if attempt:
                raise StationLogoError('No se pudo descargar el logo tras dos intentos') from None
            time.sleep(0.25)


def _uploaded_logo_data(data_uri):
    match = re.fullmatch(r'data:image/(?:png|jpeg|webp|gif|svg\+xml);base64,([A-Za-z0-9+/=]+)', data_uri or '')
    if not match:
        raise StationLogoError('El archivo debe ser PNG, JPEG, WebP, GIF o SVG')
    try:
        data = base64.b64decode(match.group(1), validate=True)
    except ValueError:
        raise StationLogoError('El archivo de logo no se pudo leer') from None
    if not data or len(data) > MAX_SOURCE_BYTES:
        raise StationLogoError('El logo está vacío o supera 2 MiB')
    return data


def _rasterize_svg(content):
    """Rasterize bounded SVG without allowing external resource fetches."""
    lowered = content.lower()
    if any(token in lowered for token in (
            b'<!doctype', b'<!entity', b'<?xml-stylesheet', b'<script', b'<foreignobject', b'@import')):
        raise StationLogoError('El SVG contiene elementos externos o no permitidos')
    if SVG_EXTERNAL_REFERENCE.search(content.decode('utf-8', errors='ignore')):
        raise StationLogoError('El SVG intenta cargar recursos externos')
    try:
        from defusedxml import ElementTree
        root = ElementTree.fromstring(content)
        if root.tag not in ('svg', '{http://www.w3.org/2000/svg}svg'):
            raise StationLogoError('El archivo no contiene un SVG válido')
        for element in root.iter():
            for key, value in element.attrib.items():
                if key.rsplit('}', 1)[-1].lower() == 'href' and value and not value.strip().startswith('#'):
                    raise StationLogoError('El SVG intenta cargar recursos externos')
                if SVG_EXTERNAL_REFERENCE.search(value) or re.search(r'u\\', value, re.IGNORECASE):
                    raise StationLogoError('El SVG intenta cargar recursos externos')
            text = element.text or ''
            if SVG_EXTERNAL_REFERENCE.search(text) or re.search(r'u\\', text, re.IGNORECASE):
                raise StationLogoError('El SVG intenta cargar recursos externos')
        import cairosvg
        return cairosvg.svg2png(bytestring=content, output_width=CANVAS_SIZE,
                                output_height=CANVAS_SIZE, unsafe=False)
    except StationLogoError:
        raise
    except Exception:
        raise StationLogoError('El archivo SVG no se pudo convertir') from None


def _trim_background(image):
    """Trim transparent or clearly uniform outer margins without cropping artwork."""
    from PIL import Image, ImageChops, ImageStat

    width, height = image.size
    alpha = image.getchannel('A')
    alpha_bbox = alpha.point(lambda value: 255 if value > 12 else 0).getbbox()
    bbox = alpha_bbox
    if bbox is None:
        return image
    if image.getextrema()[3] == (255, 255):
        rgb = image.convert('RGB')
        patch = max(1, min(width, height) // 24)
        corners = [
            rgb.crop((0, 0, patch, patch)),
            rgb.crop((width - patch, 0, width, patch)),
            rgb.crop((0, height - patch, patch, height)),
            rgb.crop((width - patch, height - patch, width, height)),
        ]
        colors = [ImageStat.Stat(corner).mean for corner in corners]
        background = [sum(color[channel] for color in colors) / len(colors) for channel in range(3)]
        if max(max(color[channel] for color in colors) -
               min(color[channel] for color in colors) for channel in range(3)) < 18:
            reference = Image.new('RGB', rgb.size, tuple(round(value) for value in background))
            difference = ImageChops.difference(rgb, reference).convert('L')
            bbox = difference.point(lambda value: 255 if value > 20 else 0).getbbox()
            if bbox is None:
                return image
    left, top, right, bottom = bbox
    pad = max(2, round(max(right - left, bottom - top) * 0.045))
    bbox = (max(0, left - pad), max(0, top - pad),
            min(width, right + pad), min(height, bottom + pad))
    if bbox == (0, 0, width, height):
        return image
    return image.crop(bbox)


def normalize_station_logo(url=None, source_data=None):
    """Return a 480x480 JPEG with detected margins trimmed and image enlarged."""
    from PIL import Image, ImageOps

    content = _uploaded_logo_data(source_data) if source_data else _download(url)
    try:
        prefix = content[:4096].lstrip(b'\xef\xbb\xbf \t\r\n')
        if prefix.startswith(b'<') and b'<svg' in prefix.lower():
            content = _rasterize_svg(content)
        with Image.open(io.BytesIO(content)) as source:
            width, height = source.size
            if (width <= 0 or height <= 0 or width > MAX_SOURCE_DIMENSION or
                    height > MAX_SOURCE_DIMENSION or width * height > MAX_SOURCE_PIXELS):
                raise StationLogoError('Las dimensiones del logo superan el límite')
            source.seek(0)
            image = ImageOps.exif_transpose(source).convert('RGBA')
            image = _trim_background(image)
            # Station artwork is inconsistent; fill the device's square logo area
            # even when this stretches a non-square source.
            image = image.resize((CANVAS_SIZE, CANVAS_SIZE), Image.Resampling.LANCZOS)
            canvas = Image.new('RGBA', (CANVAS_SIZE, CANVAS_SIZE), BACKGROUND)
            canvas.alpha_composite(image, (0, 0))
            output = io.BytesIO()
            canvas.convert('RGB').save(output, format='JPEG', quality=90, optimize=True)
            return output.getvalue()
    except StationLogoError:
        raise
    except Exception:
        raise StationLogoError('El formato del logo no se pudo convertir') from None


def store_station_logo(frame_key, station_id, source_url=None, source_data=None):
    """Normalize a directory logo, upload it to Storage, and return its key/URL."""
    import os
    from firebase_admin import storage

    bucket_name = os.getenv('FIREBASE_STORAGE_BUCKET', '').strip()
    if not bucket_name:
        raise StationLogoError('Firebase Storage no está configurado')
    data = normalize_station_logo(source_url, source_data)
    from .firebase_client import firebase

    bucket = storage.bucket(app=firebase())
    key = f'private/frames/{frame_key}/stations/{station_id}/favicon.jpg'
    blob = bucket.blob(key)
    blob.cache_control = 'public,max-age=31536000,immutable'
    try:
        blob.upload_from_string(data, content_type='image/jpeg')
    except Exception:
        try:
            blob.delete()
        except Exception:
            pass
        raise StationLogoError('No se pudo guardar el logo en Firebase Storage') from None
    url = (f'https://firebasestorage.googleapis.com/v0/b/{quote(bucket_name, safe="")}'
           f'/o/{quote(key, safe="")}?alt=media')
    return key, url
