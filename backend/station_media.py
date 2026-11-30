"""Download and normalize station logos for the ESP32 display."""
import ipaddress
import io
import socket
from urllib.error import URLError
from urllib.parse import quote, urlparse
from urllib.request import HTTPRedirectHandler, Request, build_opener

MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_SOURCE_DIMENSION = 4096
MAX_SOURCE_PIXELS = 4_194_304
CANVAS_SIZE = 480
BACKGROUND = (238, 229, 218, 255)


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
    _validate_public_https_url(url)
    request = Request(url, headers={
        'User-Agent': 'CuadroSonoro/0.1 (station logo normalizer)',
        'Accept': 'image/*',
    })
    try:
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
    except StationLogoError:
        raise
    except (OSError, URLError, TimeoutError, ValueError):
        raise StationLogoError('No se pudo descargar el logo') from None


def normalize_station_logo(url):
    """Return a 480x480 JPEG with the logo fitted without cropping."""
    from PIL import Image, ImageOps

    content = _download(url)
    try:
        with Image.open(io.BytesIO(content)) as source:
            width, height = source.size
            if (width <= 0 or height <= 0 or width > MAX_SOURCE_DIMENSION or
                    height > MAX_SOURCE_DIMENSION or width * height > MAX_SOURCE_PIXELS):
                raise StationLogoError('Las dimensiones del logo superan el límite')
            source.seek(0)
            image = ImageOps.exif_transpose(source).convert('RGBA')
            image.thumbnail((CANVAS_SIZE - 48, CANVAS_SIZE - 48), Image.Resampling.LANCZOS)
            canvas = Image.new('RGBA', (CANVAS_SIZE, CANVAS_SIZE), BACKGROUND)
            canvas.alpha_composite(image, ((CANVAS_SIZE - image.width) // 2,
                                           (CANVAS_SIZE - image.height) // 2))
            output = io.BytesIO()
            canvas.convert('RGB').save(output, format='JPEG', quality=88, optimize=True)
            return output.getvalue()
    except StationLogoError:
        raise
    except Exception:
        raise StationLogoError('El formato del logo no se pudo convertir') from None


def store_station_logo(frame_key, station_id, source_url):
    """Normalize a directory logo, upload it to Storage, and return its key/URL."""
    import os
    from firebase_admin import storage

    bucket_name = os.getenv('FIREBASE_STORAGE_BUCKET', '').strip()
    if not bucket_name:
        raise StationLogoError('Firebase Storage no está configurado')
    data = normalize_station_logo(source_url)
    from .firebase_client import firebase

    bucket = storage.bucket(app=firebase())
    key = f'private/frames/{frame_key}/stations/{station_id}/favicon.jpg'
    blob = bucket.blob(key)
    blob.cache_control = 'public,max-age=31536000,immutable'
    blob.upload_from_string(data, content_type='image/jpeg')
    url = (f'https://firebasestorage.googleapis.com/v0/b/{quote(bucket_name, safe="")}'
           f'/o/{quote(key, safe="")}?alt=media')
    return key, url
