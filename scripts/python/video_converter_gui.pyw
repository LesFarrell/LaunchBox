from __future__ import annotations

import ctypes
import json
import locale
import math
import os
import queue
import re
import shutil
import sqlite3
import subprocess
import sys
import threading
import tkinter as tk
import unicodedata
from concurrent.futures import ThreadPoolExecutor, as_completed
from contextlib import closing, suppress
from pathlib import Path
from tempfile import TemporaryDirectory
from tkinter import filedialog, messagebox, scrolledtext, ttk
from typing import Callable

VIDEO_EXTENSIONS = {
    ".avi",
    ".flv",
    ".m2ts",
    ".m4v",
    ".mkv",
    ".mov",
    ".mp4",
    ".mpeg",
    ".mpg",
    ".mts",
    ".ts",
    ".webm",
    ".wmv",
}

ENCODER_CANDIDATES = [
    "hevc_nvenc",
    "hevc_qsv",
    "hevc_amf",
    "hevc_mf",
    "hevc_d3d12va",
]
SOFTWARE_ENCODER = "libx265"
AV1_ENCODERS = ["av1_nvenc", "av1_qsv", "av1_amf", "libsvtav1", "libaom-av1"]
ENCODER_CHOICES = ["av1", *ENCODER_CANDIDATES, SOFTWARE_ENCODER, *AV1_ENCODERS]


def target_codec(encoder: str | None) -> str:
    return "av1" if encoder == "av1" or encoder in AV1_ENCODERS else "hevc"


def mp4_tag(codec: str) -> str:
    return "av01" if codec == "av1" else "hvc1"



QUALITY_PRESETS = ("high", "balanced", "small", "tiny")
COMPLETION_ACTIONS = ("nothing", "sleep", "shutdown")
ESTIMATED_VIDEO_BITRATES_KBPS = {
    360: 500,
    480: 900,
    720: 1800,
    1080: 3500,
    1440: 6500,
    2160: 12000,
}
# Encoders with a dependable 10-bit path, mapped to their pixel format.
TEN_BIT_PIXEL_FORMATS = {
    "libx265": "yuv420p10le",
    "hevc_nvenc": "p010le",
    "av1_nvenc": "p010le",
    "libsvtav1": "yuv420p10le",
    "libaom-av1": "yuv420p10le",
}
SUBPROCESS_CREATION_FLAGS = (
    subprocess.CREATE_NO_WINDOW if sys.platform == "win32" else 0
)
NUMBERED_COPY_SUFFIX = re.compile(r"(?:\s*\(\s*\d{1,3}\s*\))+$")
PARENTHESIZED_NUMBER = re.compile(r"\s*\(\s*\d+\s*\)\s*")
CONVERSION_SUFFIX = re.compile(r"(?i)(?:_mp4|\.h265|\.av1|\.part)+$")
FINGERPRINT_DATABASE = ".h265_processing.sqlite3"
FINGERPRINT_SAMPLE_FRACTIONS = (0.10, 0.30, 0.50, 0.70, 0.90)


def bundled_tool_path(name: str) -> str:
    """Use a PyInstaller-bundled media tool, falling back to PATH."""
    bundle_root = getattr(sys, "_MEIPASS", None)
    executable_name = f"{name}.exe" if sys.platform == "win32" else name
    if bundle_root:
        bundled = Path(bundle_root) / "tools" / executable_name
        if bundled.is_file():
            return str(bundled)
    return name


def ensure_tool_available(tool_name: str) -> None:
    if shutil.which(tool_name) is None and not Path(tool_name).exists():
        raise FileNotFoundError(f"Required tool not found: {tool_name}")


def run_command(command: list[str], *, capture_output: bool = False) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        text=True,
        capture_output=capture_output,
        check=False,
        creationflags=SUBPROCESS_CREATION_FLAGS,
    )


def run_ffmpeg_with_progress(
    command: list[str],
    duration: float | None,
    progress_callback: Callable[[float], None] | None,
    cancel_event: threading.Event | None = None,
) -> subprocess.CompletedProcess[str]:
    if cancel_event is not None and cancel_event.is_set():
        return subprocess.CompletedProcess(command, 130)
    if progress_callback is None and cancel_event is None:
        return run_command(command)

    progress_command = [
        *command[:-1],
        "-progress",
        "pipe:1",
        "-nostats",
        command[-1],
    ]
    if progress_callback:
        progress_callback(0.0)
    process = subprocess.Popen(
        progress_command,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        text=True,
        encoding="utf-8",
        errors="replace",
        creationflags=SUBPROCESS_CREATION_FLAGS,
    )
    assert process.stdout is not None

    output_lines: queue.Queue[str | None] = queue.Queue()

    def read_progress() -> None:
        assert process.stdout is not None
        for line in process.stdout:
            output_lines.put(line)
        output_lines.put(None)

    reader = threading.Thread(target=read_progress, daemon=True)
    reader.start()

    cancellation_requested = threading.Event()

    def watch_for_cancellation() -> None:
        if cancel_event is None:
            return
        while process.poll() is None:
            if not cancel_event.wait(timeout=0.05):
                continue
            cancellation_requested.set()
            try:
                if process.stdin is not None:
                    process.stdin.write("q\n")
                    process.stdin.flush()
                process.wait(timeout=2)
            except (BrokenPipeError, OSError, subprocess.TimeoutExpired):
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(timeout=2)
                    except subprocess.TimeoutExpired:
                        process.kill()
            return

    cancellation_watcher = threading.Thread(
        target=watch_for_cancellation,
        daemon=True,
    )
    cancellation_watcher.start()

    while True:
        try:
            raw_line = output_lines.get(timeout=0.1)
        except queue.Empty:
            if process.poll() is not None and not reader.is_alive():
                break
            continue
        if raw_line is None:
            break
        key, separator, value = raw_line.strip().partition("=")
        if not separator:
            continue
        if key == "out_time_us" and duration and duration > 0 and progress_callback:
            try:
                elapsed = int(value) / 1_000_000
            except ValueError:
                continue
            progress_callback(min(max(elapsed / duration, 0.0), 0.99))

    return_code = process.wait()
    reader.join(timeout=1)
    cancellation_watcher.join(timeout=0.2)
    if return_code == 0 and not cancellation_requested.is_set() and progress_callback:
        progress_callback(1.0)
    return subprocess.CompletedProcess(progress_command, return_code)


def safe_console_text(value: object) -> str:
    text = str(value)
    encoding = getattr(sys.stdout, "encoding", None) or locale.getpreferredencoding(False) or "utf-8"
    return text.encode(encoding, errors="replace").decode(encoding, errors="replace")


def log(message: object) -> None:
    print(safe_console_text(message))


def get_encoder_args(encoder: str, quality: str = "balanced") -> list[str]:
    if quality not in QUALITY_PRESETS:
        raise ValueError(f"Unknown quality preset: {quality}")

    if encoder in {"libsvtav1", "libaom-av1"}:
        speed, crf = {
            "high": ("5", "26"),
            "balanced": ("6", "32"),
            "small": ("8", "38"),
            "tiny": ("10", "42"),
        }[quality]
        if encoder == "libsvtav1":
            # Film tuning improves compression efficiency at the same CRF.
            return ["-preset", speed, "-crf", crf, "-svtav1-params", "tune=2"]
        return ["-cpu-used", speed, "-crf", crf, "-b:v", "0"]
    if encoder in {"hevc_nvenc", "av1_nvenc"}:
        preset, cq = {
            "high": ("p6", "22"),
            "balanced": ("p5", "26"),
            "small": ("p4", "30"),
            "tiny": ("p2", "34"),
        }[quality]
        # Full-res multi-pass refines rate control at negligible speed cost.
        return [
            "-preset", preset,
            "-rc", "vbr",
            "-cq", cq,
            "-b:v", "0",
            "-multipass", "fullres",
        ]
    if encoder == "av1_qsv":
        return ["-global_quality", {"high": "24", "balanced": "28", "small": "32", "tiny": "36"}[quality]]
    if encoder == "hevc_qsv":
        global_quality = {"high": "24", "balanced": "28", "small": "32", "tiny": "36"}[quality]
        return ["-global_quality", global_quality, "-look_ahead", "0"]
    if encoder in {"hevc_amf", "av1_amf"}:
        amf_quality = {"high": "quality", "balanced": "balanced", "small": "speed", "tiny": "speed"}[
            quality
        ]
        qvbr_quality = {"high": "22", "balanced": "26", "small": "30", "tiny": "34"}[quality]
        return [
            "-quality",
            amf_quality,
            "-rc",
            "qvbr",
            "-qvbr_quality_level",
            qvbr_quality,
        ]
    if encoder == "hevc_mf":
        mf_quality = {"high": "90", "balanced": "70", "small": "50", "tiny": "40"}[quality]
        return ["-rate_control", "quality", "-quality", mf_quality]
    if encoder == "hevc_d3d12va":
        qp = {"high": "22", "balanced": "26", "small": "30", "tiny": "34"}[quality]
        return ["-rc_mode", "CQP", "-qp", qp]
    if encoder == SOFTWARE_ENCODER:
        preset, crf = {
            "high": ("slow", "22"),
            "balanced": ("medium", "26"),
            "small": ("veryfast", "30"),
            "tiny": ("veryfast", "34"),
        }[quality]
        return ["-preset", preset, "-crf", crf]
    return []


def get_scale_filter(target_height: int | None, *, cuda: bool) -> str | None:
    if target_height is None:
        return None
    if cuda:
        return f"scale_cuda=-2:{target_height}"
    return f"scale=trunc(iw*{target_height}/ih/2)*2:{target_height}"


def encoder_works(ffmpeg: str, encoder: str) -> bool:
    command = [
        ffmpeg,
        "-hide_banner",
        "-loglevel",
        "error",
        "-f",
        "lavfi",
        "-i",
        "color=c=black:s=1280x720:d=1:r=30",
        "-frames:v",
        "30",
        "-an",
        "-c:v",
        encoder,
        *get_encoder_args(encoder),
        "-f",
        "null",
        "-",
    ]
    result = run_command(command, capture_output=True)
    return result.returncode == 0


def select_encoder(ffmpeg: str, requested_encoder: str | None) -> str:
    if requested_encoder == "av1":
        for encoder in AV1_ENCODERS:
            if encoder_works(ffmpeg, encoder):
                return encoder
        raise RuntimeError("No working AV1 encoder was found in this FFmpeg build.")
    if requested_encoder:
        if not encoder_works(ffmpeg, requested_encoder):
            raise RuntimeError(f"Requested encoder is not available: {requested_encoder}")
        return requested_encoder

    for encoder in ENCODER_CANDIDATES:
        if encoder_works(ffmpeg, encoder):
            return encoder

    if encoder_works(ffmpeg, SOFTWARE_ENCODER):
        return SOFTWARE_ENCODER

    raise RuntimeError("No working H.265 encoder was found in this FFmpeg build.")


def detect_optimal_settings(ffmpeg: str = "ffmpeg") -> dict[str, object]:
    """Functionally test encoders and return a fast, compact 1080p profile."""
    encoder = select_encoder(ffmpeg, None)
    logical_cpus = os.cpu_count() or 1
    return {
        "encoder": encoder,
        "height": 1080,
        "quality": "small",
        "audio_bitrate": 128,
        # FFmpeg/libx265 generally schedules its worker pools better than a
        # fixed limit, while hardware encoders need very little CPU limiting.
        "threads": None,
        "hardware_decode": True,
        "logical_cpus": logical_cpus,
        "hardware_encoding": encoder != SOFTWARE_ENCODER,
    }


def is_video_file(path: Path) -> bool:
    return path.is_file() and path.suffix.lower() in VIDEO_EXTENSIONS


def get_source_files(source_dir: Path, output_dir: Path) -> list[Path]:
    """Return a stable snapshot of eligible videos in filename order."""
    resolved_output_dir = output_dir.resolve()
    return [
        path
        for path in sorted(source_dir.iterdir(), key=lambda item: item.name.casefold())
        if is_video_file(path) and path.resolve().parent != resolved_output_dir
    ]


def build_output_path(source: Path, output_dir: Path, codec: str = "hevc") -> Path:
    safe_name = source.name.replace(source.suffix, "") + source.suffix.replace(".", "_")
    suffix = "av1" if codec == "av1" else "h265"
    return output_dir / f"{safe_name}.{suffix}.mp4"


def cleanup_aborted_outputs(
    source: Path, output_dir: Path, *, final_existed_before: bool, codec: str = "hevc"
) -> bool:
    """Delete files created for an aborted conversion without removing old output."""
    final_output = build_output_path(source, output_dir, codec)
    temp_output = final_output.with_name(f"{final_output.stem}.part{final_output.suffix}")
    cleanup_paths = [temp_output]
    if not final_existed_before:
        cleanup_paths.append(final_output)

    cleanup_ok = True
    for path in cleanup_paths:
        try:
            existed = path.exists()
            path.unlink(missing_ok=True)
        except OSError as exception:
            cleanup_ok = False
            log(f"[failed] Could not delete aborted output {path.name}: {exception}")
        else:
            if existed:
                log(f"[abort cleanup] Deleted {path.name}")
    return cleanup_ok


def filename_without_copy_number(filename: str) -> str:
    """Remove trailing copy markers such as ``(1)`` from a filename."""
    path = Path(filename)
    cleaned_stem = NUMBERED_COPY_SUFFIX.sub("", path.stem).rstrip()
    return f"{cleaned_stem}{path.suffix}"


def cleaned_output_filename(filename: str) -> str:
    """Return a readable MP4 name without accumulated conversion suffixes."""
    path = Path(unicodedata.normalize("NFKC", filename))
    stem = CONVERSION_SUFFIX.sub("", path.stem)
    stem = PARENTHESIZED_NUMBER.sub(" ", stem)
    stem = " ".join(stem.split()).rstrip(".")
    return f"{stem or 'video'}.mp4"


def normalized_deduplication_stem(filename: str) -> str:
    """Normalize a filename for comparison without changing it on disk."""
    cleaned = cleaned_output_filename(filename)
    stem = PARENTHESIZED_NUMBER.sub(" ", Path(cleaned).stem)
    return " ".join(stem.split()).casefold()


def recycle_source_matches_by_normalized_name(
    source_dir: Path, output_dir: Path
) -> tuple[int, int]:
    """Recycle sources matching output names without renaming either folder."""
    if source_dir.resolve() == output_dir.resolve():
        raise ValueError("The output folder must be different from the source folder.")
    if not source_dir.is_dir():
        raise FileNotFoundError(f"Source folder does not exist: {source_dir}")
    if not output_dir.is_dir():
        raise FileNotFoundError(f"Output folder does not exist: {output_dir}")

    output_names = {
        normalized_deduplication_stem(path.name)
        for path in output_dir.iterdir()
        if is_video_file(path)
    }
    recycled = 0
    failures = 0
    for source in get_source_files(source_dir, output_dir):
        if normalized_deduplication_stem(source.name) not in output_names:
            continue
        try:
            move_to_recycle_bin(source)
        except OSError as exception:
            failures += 1
            log(f"[failed] Could not recycle matching source {source.name}: {exception}")
        else:
            recycled += 1
            log(f"[recycled match] {source.name}")
    return recycled, failures


def duplicate_file_size(path: Path) -> int:
    """Return a sortable file size, tolerating a file disappearing mid-scan."""
    try:
        return path.stat().st_size
    except OSError:
        return -1


def plan_media_duplicate_cleanup(
    ffprobe: str,
    sources: list[Path],
    cancel_event: threading.Event | None = None,
    *,
    log_warnings: bool = True,
    metadata_cache: dict[Path, dict[str, object] | None] | None = None,
) -> tuple[list[Path], list[tuple[Path, str]]]:
    """Plan duplicate removal for equal length, resolution, and video encoding."""
    metadata: list[tuple[Path, tuple[int, int], float, str]] = []
    for source in sources:
        if cancel_event is not None and cancel_event.is_set():
            break
        video = (
            metadata_cache[source]
            if metadata_cache is not None and source in metadata_cache
            else get_video_metadata(ffprobe, source)
        )
        if video is None:
            if log_warnings:
                log(
                    f"[warning] Could not compare resolution, duration, and encoding for "
                    f"{source.name}; keeping it"
                )
            continue
        duration = float(video["duration"])
        if math.isfinite(duration):
            dimensions = (int(video["width"]), int(video["height"]))
            metadata.append((source, dimensions, duration, str(video["codec"]).casefold()))

    parents = list(range(len(metadata)))

    def find(index: int) -> int:
        while parents[index] != index:
            parents[index] = parents[parents[index]]
            index = parents[index]
        return index

    def union(left: int, right: int) -> None:
        left_root = find(left)
        right_root = find(right)
        if left_root != right_root:
            parents[right_root] = left_root

    # Adjacent durations are enough to connect each matching group.
    ordered = sorted(
        range(len(metadata)),
        key=lambda index: (metadata[index][1], metadata[index][3], metadata[index][2]),
    )
    for left, right in zip(ordered, ordered[1:]):
        _, left_dimensions, left_duration, left_codec = metadata[left]
        _, right_dimensions, right_duration, right_codec = metadata[right]
        if (
            left_dimensions == right_dimensions
            and right_duration - left_duration <= 0.1
            and left_codec == right_codec
        ):
            union(left, right)

    groups: dict[int, list[tuple[Path, tuple[int, int], float, str]]] = {}
    for index, item in enumerate(metadata):
        groups.setdefault(find(index), []).append(item)

    deletions: list[tuple[Path, str]] = []
    for group in groups.values():
        if len(group) < 2:
            continue
        survivor, dimensions, duration, codec = sorted(
            group,
            key=lambda item: (
                -duplicate_file_size(item[0]),
                filename_without_copy_number(item[0].name) != item[0].name,
                item[0].name.casefold(),
            ),
        )[0]
        width, height = dimensions
        deletions.extend(
            (
                source,
                f"same {width}x{height} resolution, {duration:.2f}s length, "
                f"and {codec} encoding as {survivor.name}",
            )
            for source, _dimensions, _duration, _codec in group
            if source != survivor
        )

    deletions.sort(
        key=lambda item: (duplicate_file_size(item[0]), item[0].name.casefold())
    )
    deletion_paths = {source for source, _reason in deletions}
    remaining = [source for source in sources if source not in deletion_paths]
    return remaining, deletions


def remove_media_duplicate_sources(
    ffprobe: str,
    sources: list[Path],
    cancel_event: threading.Event | None = None,
) -> tuple[list[Path], int, int]:
    """Recycle smaller videos with matching length, resolution, and encoding."""
    remaining, deletions = plan_media_duplicate_cleanup(
        ffprobe, sources, cancel_event=cancel_event
    )
    deleted = 0
    failures = 0
    for source, reason in deletions:
        if cancel_event is not None and cancel_event.is_set():
            break
        try:
            move_to_recycle_bin(source)
        except OSError as exception:
            failures += 1
            log(f"[failed] Could not delete media duplicate {source.name}: {exception}")
        else:
            deleted += 1
            log(f"[duplicate media] Recycled {source.name}: {reason}")
    return remaining, deleted, failures


def validate_video(ffprobe: str, path: Path) -> bool:
    if not path.exists() or path.stat().st_size == 0:
        return False

    command = [
        ffprobe,
        "-v",
        "error",
        "-select_streams",
        "v:0",
        "-show_entries",
        "stream=codec_name,height,width",
        "-of",
        "csv=p=0",
        str(path),
    ]
    result = run_command(command, capture_output=True)
    return result.returncode == 0 and bool(result.stdout.strip())


def get_video_metadata(ffprobe: str, path: Path) -> dict[str, object] | None:
    """Read the source metadata needed by processing in one FFprobe call."""
    command = [
        ffprobe,
        "-v",
        "error",
        "-select_streams",
        "v:0",
        "-show_entries",
        "stream=codec_name,width,height:format=duration",
        "-of",
        "json",
        str(path),
    ]
    result = run_command(command, capture_output=True)
    if result.returncode != 0:
        return None
    try:
        data = json.loads(result.stdout)
        stream = data["streams"][0]
        duration = float(data["format"]["duration"])
        return {
            "codec": str(stream["codec_name"]),
            "width": int(stream["width"]),
            "height": int(stream["height"]),
            "duration": duration,
        }
    except (KeyError, IndexError, TypeError, ValueError, json.JSONDecodeError):
        return None


def perceptual_frame_hash(frame: bytes) -> str:
    """Return a 64-bit difference hash for one 9x8 grayscale frame."""
    if len(frame) != 72:
        raise ValueError(f"Expected 72 grayscale bytes, received {len(frame)}")
    bits = 0
    for row in range(8):
        offset = row * 9
        for column in range(8):
            bits = (bits << 1) | (frame[offset + column] > frame[offset + column + 1])
    return f"{bits:016x}"


def extract_sampled_frame_hashes(
    ffmpeg: str, source: Path, duration: float
) -> list[str] | None:
    """Decode five tiny frames and return compression-tolerant visual hashes."""
    if duration <= 0:
        return None
    hashes: list[str] = []
    for fraction in FINGERPRINT_SAMPLE_FRACTIONS:
        timestamp = max(0.0, min(duration - 0.01, duration * fraction))
        command = [
            ffmpeg,
            "-v",
            "error",
            "-ss",
            f"{timestamp:.3f}",
            "-i",
            str(source),
            "-frames:v",
            "1",
            "-vf",
            "scale=9:8:flags=area,format=gray",
            "-f",
            "rawvideo",
            "pipe:1",
        ]
        result = subprocess.run(
            command,
            capture_output=True,
            check=False,
            creationflags=SUBPROCESS_CREATION_FLAGS,
        )
        if result.returncode != 0 or len(result.stdout) < 72:
            return None
        hashes.append(perceptual_frame_hash(result.stdout[:72]))
    return hashes


def build_video_fingerprint(
    ffmpeg: str,
    ffprobe: str,
    source: Path,
    metadata: dict[str, object] | None = None,
) -> dict[str, object] | None:
    metadata = metadata or get_video_metadata(ffprobe, source)
    if metadata is None:
        return None
    duration = float(metadata["duration"])
    if duration is None or duration <= 0:
        return None
    hashes = extract_sampled_frame_hashes(ffmpeg, source, duration)
    if hashes is None or len(hashes) != len(FINGERPRINT_SAMPLE_FRACTIONS):
        return None
    return {
        "duration": duration,
        "width": metadata.get("width"),
        "height": metadata.get("height"),
        "hashes": hashes,
    }


def fingerprint_database_path(output_dir: Path) -> Path:
    return output_dir / FINGERPRINT_DATABASE


def initialize_fingerprint_database(output_dir: Path) -> sqlite3.Connection:
    output_dir.mkdir(parents=True, exist_ok=True)
    connection = sqlite3.connect(fingerprint_database_path(output_dir), timeout=10)
    connection.execute(
        """
        CREATE TABLE IF NOT EXISTS processed_videos (
            id INTEGER PRIMARY KEY,
            source_name TEXT NOT NULL,
            output_path TEXT NOT NULL,
            duration REAL NOT NULL,
            width INTEGER,
            height INTEGER,
            frame_hashes TEXT NOT NULL,
            processed_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
        )
        """
    )
    connection.execute(
        "CREATE INDEX IF NOT EXISTS processed_duration "
        "ON processed_videos(duration)"
    )
    return connection


def hash_distance(left: str, right: str) -> int:
    return (int(left, 16) ^ int(right, 16)).bit_count()


def fingerprints_match(
    left: dict[str, object], right: dict[str, object]
) -> bool:
    left_duration = float(left["duration"])
    right_duration = float(right["duration"])
    duration_tolerance = max(0.25, min(left_duration, right_duration) * 0.001)
    if abs(left_duration - right_duration) > duration_tolerance:
        return False
    left_dimensions = (left.get("width"), left.get("height"))
    right_dimensions = (right.get("width"), right.get("height"))
    if None not in left_dimensions + right_dimensions and left_dimensions != right_dimensions:
        return False
    left_hashes = list(left["hashes"])
    right_hashes = list(right["hashes"])
    if len(left_hashes) != 5 or len(right_hashes) != 5:
        return False
    distances = [
        hash_distance(str(left_hash), str(right_hash))
        for left_hash, right_hash in zip(left_hashes, right_hashes)
    ]
    return max(distances) <= 8 and sum(distances) <= 24


def find_processed_fingerprint_match(
    output_dir: Path, fingerprint: dict[str, object], codec: str = "hevc"
) -> tuple[str, str] | None:
    database = fingerprint_database_path(output_dir)
    if not database.exists():
        return None
    duration = float(fingerprint["duration"])
    tolerance = max(0.25, duration * 0.001)
    with closing(sqlite3.connect(database, timeout=10)) as connection:
        with closing(
            connection.execute(
                "SELECT source_name, output_path, duration, width, height, "
                "frame_hashes FROM processed_videos "
                "WHERE duration BETWEEN ? AND ?",
                (duration - tolerance, duration + tolerance),
            )
        ) as rows:
            for source_name, output_path, stored_duration, width, height, raw_hashes in rows:
                try:
                    stored = {
                        "duration": stored_duration,
                        "width": width,
                        "height": height,
                        "hashes": json.loads(raw_hashes),
                    }
                    if str(output_path).casefold().endswith(".av1.mp4") != (codec == "av1"):
                        continue
                    output_exists = Path(output_path).is_file()
                except (TypeError, ValueError, json.JSONDecodeError, OSError):
                    continue
                if output_exists and fingerprints_match(fingerprint, stored):
                    return str(source_name), str(output_path)
    return None


def record_processed_fingerprint(
    output_dir: Path,
    source: Path,
    output: Path,
    fingerprint: dict[str, object],
) -> None:
    with closing(initialize_fingerprint_database(output_dir)) as connection:
        with connection:
            resolved_output = str(output.resolve())
            connection.execute(
                "DELETE FROM processed_videos WHERE output_path = ?", (resolved_output,)
            )
            connection.execute(
                "INSERT INTO processed_videos "
                "(source_name, output_path, duration, width, height, frame_hashes) "
                "VALUES (?, ?, ?, ?, ?, ?)",
                (
                    source.name,
                    resolved_output,
                    float(fingerprint["duration"]),
                    fingerprint.get("width"),
                    fingerprint.get("height"),
                    json.dumps(fingerprint["hashes"]),
                ),
            )


def safely_record_processed_fingerprint(
    output_dir: Path,
    source: Path,
    output: Path,
    fingerprint: dict[str, object] | None,
) -> None:
    if fingerprint is None:
        return
    try:
        record_processed_fingerprint(output_dir, source, output, fingerprint)
    except (OSError, sqlite3.Error, TypeError, ValueError) as exception:
        log(f"[fingerprint warning] Could not update processing history: {exception}")





def get_video_height(ffprobe: str, path: Path) -> int | None:
    command = [
        ffprobe,
        "-v",
        "error",
        "-select_streams",
        "v:0",
        "-show_entries",
        "stream=height",
        "-of",
        "csv=p=0",
        str(path),
    ]
    result = run_command(command, capture_output=True)
    if result.returncode != 0:
        return None

    raw_height = result.stdout.strip().splitlines()
    if not raw_height:
        return None

    try:
        return int(raw_height[0].strip())
    except ValueError:
        return None





def move_to_recycle_bin(path: Path) -> None:
    """Move one file to the platform's desktop recycle bin without dialogs."""
    if sys.platform.startswith("linux"):
        gio = shutil.which("gio")
        if gio is None:
            raise OSError("Linux desktop trash is unavailable because gio was not found.")
        result = run_command([gio, "trash", str(path.resolve())], capture_output=True)
        if result.returncode != 0:
            detail = result.stderr.strip() or result.stdout.strip()
            raise OSError(detail or f"Linux could not recycle {path.name}")
        return

    if sys.platform != "win32":
        raise OSError("Moving files to the recycle bin is not supported on this platform.")

    class SHFILEOPSTRUCTW(ctypes.Structure):
        _fields_ = [
            ("hwnd", ctypes.c_void_p),
            ("wFunc", ctypes.c_uint),
            ("pFrom", ctypes.c_wchar_p),
            ("pTo", ctypes.c_wchar_p),
            ("fFlags", ctypes.c_ushort),
            ("fAnyOperationsAborted", ctypes.c_int),
            ("hNameMappings", ctypes.c_void_p),
            ("lpszProgressTitle", ctypes.c_wchar_p),
        ]

    operation = SHFILEOPSTRUCTW()
    operation.wFunc = 3  # FO_DELETE
    operation.pFrom = str(path.resolve()) + "\0\0"
    operation.fFlags = 0x0040 | 0x0010 | 0x0400 | 0x0004
    result = ctypes.windll.shell32.SHFileOperationW(ctypes.byref(operation))
    if result != 0:
        raise OSError(result, f"Windows could not recycle {path.name}")
    if operation.fAnyOperationsAborted:
        raise OSError(f"Recycling was cancelled for {path.name}")





def recycle_files_below_limits(
    ffprobe: str,
    sources: list[Path],
    minimum_height: int | None = None,
    minimum_duration: float | None = None,
    minimum_size_bytes: int | None = None,
    cancel_event: threading.Event | None = None,
) -> tuple[list[Path], int, int]:
    """Recycle sources below any enabled limit and return batch counts."""
    if not any((minimum_height, minimum_duration, minimum_size_bytes)):
        return sources, 0, 0

    remaining: list[Path] = []
    recycled = 0
    failures = 0
    for source in sources:
        if cancel_event is not None and cancel_event.is_set():
            remaining.append(source)
            continue

        reasons = get_recycle_reasons(
            ffprobe,
            source,
            minimum_height=minimum_height,
            minimum_duration=minimum_duration,
            minimum_size_bytes=minimum_size_bytes,
        )
        if not reasons:
            remaining.append(source)
            continue

        try:
            move_to_recycle_bin(source)
        except OSError as exception:
            failures += 1
            log(f"[failed] Could not recycle {source.name}: {exception}")
        else:
            recycled += 1
            log(f"[recycled] {source.name} ({'; '.join(reasons)})")

    return remaining, recycled, failures


def get_recycle_reasons(
    ffprobe: str,
    source: Path,
    minimum_height: int | None = None,
    minimum_duration: float | None = None,
    minimum_size_bytes: int | None = None,
    log_warnings: bool = True,
    metadata_cache: dict[Path, dict[str, object] | None] | None = None,
) -> list[str]:
    """Describe enabled pre-processing limits that a source falls below."""
    reasons: list[str] = []
    if minimum_size_bytes:
        source_size = source.stat().st_size
        if source_size < minimum_size_bytes:
            reasons.append(
                f"{format_byte_size(source_size)} is below "
                f"{format_byte_size(minimum_size_bytes)}"
            )

    has_cached_metadata = metadata_cache is not None and source in metadata_cache
    metadata = metadata_cache[source] if has_cached_metadata else None
    if minimum_height:
        source_height = (
            int(metadata["height"])
            if metadata is not None
            else None
            if has_cached_metadata
            else get_video_height(ffprobe, source)
        )
        if source_height is None:
            if log_warnings:
                log(f"[warning] Could not determine resolution for {source.name}")
        elif source_height < minimum_height:
            reasons.append(f"{source_height}p is below {minimum_height}p")

    if minimum_duration:
        source_duration = (
            float(metadata["duration"])
            if metadata is not None
            else None
            if has_cached_metadata
            else get_video_duration(ffprobe, source)
        )
        if source_duration is None:
            if log_warnings:
                log(f"[warning] Could not determine duration for {source.name}")
        elif source_duration < minimum_duration:
            reasons.append(f"{source_duration:.1f}s is below {minimum_duration:g}s")

    return reasons


def get_video_duration(ffprobe: str, path: Path) -> float | None:
    command = [
        ffprobe,
        "-v",
        "error",
        "-show_entries",
        "format=duration",
        "-of",
        "default=noprint_wrappers=1:nokey=1",
        str(path),
    ]
    result = run_command(command, capture_output=True)
    if result.returncode != 0:
        return None

    raw_duration = result.stdout.strip()
    if not raw_duration:
        return None

    try:
        return float(raw_duration)
    except ValueError:
        return None


def format_byte_size(size: int) -> str:
    value = float(size)
    for unit in ("B", "KB", "MB", "GB", "TB"):
        if value < 1024 or unit == "TB":
            return f"{value:.1f} {unit}" if unit != "B" else f"{int(value)} B"
        value /= 1024
    return f"{size} B"


def estimated_video_bitrate(height: int, quality: str) -> int:
    if quality not in QUALITY_PRESETS:
        raise ValueError(f"Unknown quality preset: {quality}")

    heights = sorted(ESTIMATED_VIDEO_BITRATES_KBPS)
    nearest_height = min(heights, key=lambda candidate: abs(candidate - height))
    base_bitrate = ESTIMATED_VIDEO_BITRATES_KBPS[nearest_height]
    quality_multiplier = {
        "high": 1.35,
        "balanced": 1.0,
        "small": 0.7,
        "tiny": 0.5,
    }[quality]
    return round(base_bitrate * quality_multiplier)


def estimate_output_size(
    ffprobe: str,
    sources: list[Path],
    target_height: int | None,
    quality: str,
    audio_bitrate: int,
    include_audio: bool,
    metadata_cache: dict[Path, dict[str, object] | None] | None = None,
) -> tuple[int, int]:
    """Return an approximate output byte count and number of fallback estimates."""
    estimated_bytes = 0
    fallback_count = 0
    for source in sources:
        if metadata_cache is not None and source in metadata_cache:
            metadata = metadata_cache[source]
        else:
            result = run_command(
                [
                    ffprobe,
                    "-v", "error",
                    "-select_streams", "v:0",
                    "-show_entries", "stream=height:format=duration",
                    "-of", "json",
                    str(source),
                ],
                capture_output=True,
            )
            try:
                metadata = json.loads(result.stdout) if result.returncode == 0 else {}
                metadata = {
                    "duration": float(metadata["format"]["duration"]),
                    "height": int(metadata["streams"][0]["height"]),
                }
            except (ValueError, TypeError, KeyError, IndexError):
                metadata = None
        try:
            if metadata is None:
                raise ValueError("Video metadata is unavailable")
            duration = float(metadata["duration"])
            source_height = int(metadata["height"])
        except (ValueError, TypeError, KeyError):
            fallback_count += 1
            estimated_bytes += round(source.stat().st_size * 0.7)
            continue

        output_height = target_height or source_height
        total_bitrate = estimated_video_bitrate(output_height, quality)
        if include_audio:
            total_bitrate += audio_bitrate
        estimated_bytes += round(duration * total_bitrate * 1000 / 8)

    return estimated_bytes, fallback_count


def delete_file(path: Path) -> None:
    path.unlink()
    log(f"[deleted] {path.name}")


def handle_original_after_success(
    source: Path, *, keep_original: bool, recycle_original: bool
) -> bool:
    if keep_original:
        return True
    try:
        if recycle_original:
            move_to_recycle_bin(source)
            log(f"[recycled original] {source.name}")
        else:
            delete_file(source)
    except OSError as exception:
        log(f"[failed] Output was saved, but the original was kept: {exception}")
        return False
    return True


def perform_completion_action(action: str) -> None:
    if action not in COMPLETION_ACTIONS:
        raise ValueError(f"Unknown completion action: {action}")
    if action == "nothing":
        return
    if sys.platform != "win32":
        raise OSError("Sleep and shutdown completion actions require Windows.")

    if action == "sleep":
        if not ctypes.windll.powrprof.SetSuspendState(False, True, False):
            raise OSError("Windows could not put the computer to sleep.")
        return

    result = run_command(
        [
            "shutdown.exe",
            "/s",
            "/t",
            "60",
            "/c",
            "Video conversion completed successfully.",
        ],
        capture_output=True,
    )
    if result.returncode != 0:
        detail = result.stderr.strip() or result.stdout.strip()
        raise OSError(detail or "Windows could not schedule shutdown.")


def build_ffmpeg_command(
    ffmpeg: str,
    source: Path,
    destination: Path,
    encoder: str,
    faststart: bool,
    decode_mode: str,
    target_height: int | None = 720,
    quality: str = "balanced",
    audio_bitrate: int = 160,
    include_audio: bool = True,
    thread_count: int | None = None,
    ten_bit: bool = False,
    mono_audio: bool = False,
) -> list[str]:
    if decode_mode not in {"cuda", "auto", "software"}:
        raise ValueError(f"Unknown decode mode: {decode_mode}")

    cuda_decode = decode_mode == "cuda"
    if cuda_decode:
        command = [
            ffmpeg,
            "-y",
            "-hide_banner",
            "-stats",
            "-hwaccel",
            "cuda",
            "-hwaccel_output_format",
            "cuda",
            "-i",
            str(source),
            "-map",
            "0:v:0",
        ]
        scale_filter = get_scale_filter(target_height, cuda=True)
    else:
        command = [
            ffmpeg,
            "-y",
            "-hide_banner",
            "-stats",
        ]
        if decode_mode == "auto":
            command.extend(["-hwaccel", "auto"])
        command.extend(["-i", str(source), "-map", "0:v:0"])
        scale_filter = get_scale_filter(target_height, cuda=False)

    if thread_count:
        input_index = command.index("-i")
        command[input_index:input_index] = [
            "-threads",
            str(thread_count),
            "-filter_threads",
            str(thread_count),
        ]
    if include_audio:
        command.extend(["-map", "0:a?"])
    command.append("-sn")
    if scale_filter:
        command.extend(["-vf", scale_filter])
    command.extend(
        ["-c:v", encoder, *get_encoder_args(encoder, quality), "-tag:v", mp4_tag(target_codec(encoder))]
    )
    if thread_count:
        command.extend(["-threads:v", str(thread_count)])
    if not cuda_decode:
        pix_fmt = TEN_BIT_PIXEL_FORMATS.get(encoder) if ten_bit else None
        if pix_fmt is None:
            if ten_bit:
                log(
                    f"[10-bit] {encoder} has no 10-bit path here; "
                    f"using 8-bit for {source.name}"
                )
            pix_fmt = "yuv420p"
        command.extend(["-pix_fmt", pix_fmt])
    elif ten_bit:
        log(f"[10-bit] Ignored for {source.name}: CUDA decode keeps 8-bit video")
    if include_audio:
        command.extend(["-c:a", "aac", "-b:a", f"{audio_bitrate}k"])
        if mono_audio:
            command.extend(["-ac", "1"])
    else:
        command.append("-an")
    if faststart:
        command.extend(["-movflags", "+faststart"])
    command.append(str(destination))
    return command


def build_stream_copy_command(
    ffmpeg: str,
    source: Path,
    destination: Path,
    faststart: bool,
    audio_bitrate: int = 160,
    include_audio: bool = True,
    thread_count: int | None = None,
    codec: str = "hevc",
    mono_audio: bool = False,
) -> list[str]:
    command = [
        ffmpeg,
        "-y",
        "-hide_banner",
        "-stats",
    ]
    if thread_count:
        command.extend(["-threads", str(thread_count)])
    command.extend(["-i", str(source), "-map", "0:v:0"])
    if include_audio:
        command.extend(["-map", "0:a?"])
    command.extend(["-sn", "-c:v", "copy", "-tag:v", mp4_tag(codec)])
    if include_audio:
        command.extend(["-c:a", "aac", "-b:a", f"{audio_bitrate}k"])
        if mono_audio:
            command.extend(["-ac", "1"])
    else:
        command.append("-an")
    if faststart:
        command.extend(["-movflags", "+faststart"])
    command.append(str(destination))
    return command


def video_stream_duration(
    ffprobe: str, path: Path, *, require_aligned_start: bool = False
) -> float | None:
    result = run_command(
        [
            ffprobe, "-v", "error", "-select_streams", "v:0",
            "-show_entries", "stream=start_time,duration:format=start_time",
            "-of", "json", str(path),
        ],
        capture_output=True,
    )
    if result.returncode != 0:
        return None
    try:
        metadata = json.loads(result.stdout)
        stream = metadata["streams"][0]
        duration = float(stream["duration"])
        # The join starts video at zero while audio keeps its source timing.
        if require_aligned_start and (
            abs(float(stream["start_time"]) - float(metadata["format"]["start_time"]))
            > 0.001
        ):
            return None
    except (IndexError, KeyError, TypeError, ValueError):
        return None
    if math.isfinite(duration) and duration > 0:
        return duration
    return None


def encode_video_segments(
    ffmpeg: str,
    ffprobe: str,
    source: Path,
    destination: Path,
    video_command: list[str],
    segment_count: int,
    faststart: bool,
    include_audio: bool,
    audio_bitrate: int,
    progress_callback: Callable[[float], None] | None,
    cancel_event: threading.Event | None,
    mono_audio: bool = False,
) -> bool:
    duration = video_stream_duration(ffprobe, source, require_aligned_start=True)
    if duration is None or duration < segment_count:
        return False

    log(f"[segments] Encoding {segment_count} parts of {source.name}")
    input_index = video_command.index("-i")
    progress = [0.0] * segment_count
    progress_lock = threading.Lock()
    part_duration = duration / segment_count

    with TemporaryDirectory(prefix="h265-segments-", dir=destination.parent) as folder:
        parts = [Path(folder) / f"part-{index}.mp4" for index in range(segment_count)]

        def encode_part(index: int) -> bool:
            def report(fraction: float) -> None:
                if progress_callback:
                    with progress_lock:
                        progress[index] = fraction
                        progress_callback(0.9 * sum(progress) / segment_count)

            command = [
                *video_command[:input_index],
                "-ss", f"{part_duration * index:.9f}",
                *video_command[input_index:-1],
                "-t", f"{part_duration:.9f}", str(parts[index]),
            ]
            result = run_ffmpeg_with_progress(
                command, part_duration, report, cancel_event
            )
            return result.returncode == 0

        with ThreadPoolExecutor(max_workers=segment_count) as pool:
            encoded = list(pool.map(encode_part, range(segment_count)))
        if not all(encoded) or (cancel_event is not None and cancel_event.is_set()):
            return False

        manifest = Path(folder) / "parts.ffconcat"
        manifest.write_text(
            "".join(f"file '{part.name}'\n" for part in parts), encoding="ascii"
        )
        command = [
            ffmpeg, "-y", "-hide_banner", "-f", "concat", "-safe", "1",
            "-i", str(manifest),
        ]
        if include_audio:
            command.extend(["-i", str(source)])
        tag = video_command[video_command.index("-tag:v") + 1]
        command.extend(["-map", "0:v:0", "-c:v", "copy", "-tag:v", tag])
        if include_audio:
            command.extend(["-map", "1:a?", "-c:a", "aac", "-b:a", f"{audio_bitrate}k"])
            if mono_audio:
                command.extend(["-ac", "1"])
        if faststart:
            command.extend(["-movflags", "+faststart"])
        command.append(str(destination))

        def report_join(fraction: float) -> None:
            if progress_callback:
                progress_callback(0.9 + 0.09 * fraction)

        result = run_ffmpeg_with_progress(command, duration, report_join, cancel_event)
        if result.returncode != 0:
            return False
        output_duration = video_stream_duration(ffprobe, destination)
        return output_duration is not None and abs(output_duration - duration) <= 0.1


def process_file(
    ffmpeg: str,
    ffprobe: str,
    encoder: str,
    source: Path,
    output_dir: Path,
    keep_originals: bool,
    faststart: bool,
    target_height: int | None = 720,
    quality: str = "balanced",
    audio_bitrate: int = 160,
    include_audio: bool = True,
    overwrite_existing: bool = False,
    progress_callback: Callable[[float], None] | None = None,
    thread_count: int | None = None,
    cancel_event: threading.Event | None = None,
    hardware_decode: bool = True,
    recycle_originals: bool = False,
    segment_count: int = 1,
    ten_bit: bool = False,
    mono_audio: bool = False,
) -> bool:
    if cancel_event is not None and cancel_event.is_set():
        log(f"[aborted] Skipped {source.name}")
        return False

    # Reading the first video stream also verifies that the source is readable.
    source_metadata = get_video_metadata(ffprobe, source)
    if source_metadata is None:
        log(f"[invalid source] Skipped {source.name}; metadata could not be read")
        return False
    source_codec = str(source_metadata["codec"])
    source_height = int(source_metadata["height"])
    source_duration = float(source_metadata["duration"])

    try:
        log(f"[fingerprint] Sampling {source.name}")
        source_fingerprint = build_video_fingerprint(
            ffmpeg, ffprobe, source, source_metadata
        )
    except (OSError, ValueError, subprocess.SubprocessError) as exception:
        source_fingerprint = None
        log(f"[fingerprint warning] Could not fingerprint {source.name}: {exception}")
    if source_fingerprint is None:
        log(f"[fingerprint warning] No fingerprint available for {source.name}")

    codec = target_codec(encoder)
    final_output = build_output_path(source, output_dir, codec)
    temp_output = final_output.with_name(f"{final_output.stem}.part{final_output.suffix}")

    # A complete output is the per-file record that this source was processed.
    if final_output.exists() and not overwrite_existing:
        if validate_video(ffprobe, final_output):
            output_duration = get_video_duration(ffprobe, final_output)
            if (
                source_duration is not None
                and output_duration is not None
                and output_duration + 0.1 >= source_duration
            ):
                if cancel_event is not None and cancel_event.is_set():
                    log(f"[aborted] Kept source: {source.name}")
                    return False
                safely_record_processed_fingerprint(
                    output_dir, source, final_output, source_fingerprint
                )
                try:
                    move_to_recycle_bin(source)
                except OSError as exception:
                    log(
                        f"[failed] Could not recycle already processed source "
                        f"{source.name}: {exception}"
                    )
                    return False
                log(
                    f"[already processed] Recycled {source.name}; "
                    f"valid output exists: {final_output.name}"
                )
                if progress_callback:
                    progress_callback(1.0)
                return True

            log(f"[replace] Existing output is shorter than source: {final_output.name}")
        else:
            log(f"[replace] Replacing invalid output: {final_output.name}")
    elif final_output.exists():
        log(f"[replace] Replacing existing output: {final_output.name}")

    if source_fingerprint is not None and not overwrite_existing:
        try:
            fingerprint_match = find_processed_fingerprint_match(
                output_dir, source_fingerprint, codec
            )
        except (OSError, sqlite3.Error, TypeError, ValueError) as exception:
            fingerprint_match = None
            log(f"[fingerprint warning] Could not search processing history: {exception}")
        if fingerprint_match is not None:
            matched_source, matched_output = fingerprint_match
            if cancel_event is not None and cancel_event.is_set():
                log(f"[aborted] Kept source: {source.name}")
                return False
            try:
                move_to_recycle_bin(source)
            except OSError as exception:
                log(
                    f"[failed] Could not recycle fingerprint duplicate "
                    f"{source.name}: {exception}"
                )
                return False
            log(
                f"[fingerprint duplicate] Recycled {source.name}; matches "
                f"processed source {matched_source} ({matched_output})"
            )
            if progress_callback:
                progress_callback(1.0)
            return True

    if temp_output.exists():
        temp_output.unlink()

    height_matches = target_height is None or source_height == target_height
    if source_codec == codec and height_matches:
        height_label = "its original height" if target_height is None else f"{target_height}p"
        log(f"[remux] Source is already {codec.upper()} at {height_label}: {source.name}")
        result = run_ffmpeg_with_progress(
            build_stream_copy_command(
                ffmpeg,
                source,
                temp_output,
                codec=codec,
                faststart=faststart,
                audio_bitrate=audio_bitrate,
                include_audio=include_audio,
                thread_count=thread_count,
                mono_audio=mono_audio,
            ),
            source_duration,
            progress_callback,
            cancel_event,
        )
        if cancel_event is not None and cancel_event.is_set():
            temp_output.unlink(missing_ok=True)
            log(f"[aborted] Kept source: {source.name}")
            return False
        if result.returncode != 0:
            temp_output.unlink(missing_ok=True)
            log(f"[failed] {codec.upper()} remux failed for {source.name}")
            return False
        if not validate_video(ffprobe, temp_output):
            temp_output.unlink(missing_ok=True)
            log(f"[failed] Passthrough output validation failed for {source.name}")
            return False
        if cancel_event is not None and cancel_event.is_set():
            temp_output.unlink(missing_ok=True)
            log(f"[aborted] Kept source: {source.name}")
            return False
        temp_output.replace(final_output)
        log(f"[saved] {final_output}")
        safely_record_processed_fingerprint(
            output_dir, source, final_output, source_fingerprint
        )
        return handle_original_after_success(
            source,
            keep_original=keep_originals,
            recycle_original=recycle_originals,
        )

    log(f"[convert] {source.name} -> {final_output.name}")
    if hardware_decode and encoder in {"hevc_nvenc", "av1_nvenc"} and source_codec != "av1":
        decode_mode = "cuda"
        log(f"[decode] Trying CUDA hardware decoding for {source.name}")
    elif hardware_decode:
        decode_mode = "auto"
        log(f"[decode] Trying automatic hardware decoding for {source.name}")
    else:
        decode_mode = "software"
        log(f"[decode] Hardware decoding disabled for {source.name}")
    command = build_ffmpeg_command(
        ffmpeg,
        source,
        temp_output,
        encoder,
        faststart,
        decode_mode=decode_mode,
        target_height=target_height,
        quality=quality,
        audio_bitrate=audio_bitrate,
        include_audio=include_audio,
        thread_count=thread_count,
        ten_bit=ten_bit,
        mono_audio=mono_audio,
    )
    segmented = False
    if segment_count > 1:
        video_command = build_ffmpeg_command(
            ffmpeg, source, temp_output, encoder, faststart=False,
            decode_mode=decode_mode, target_height=target_height, quality=quality,
            include_audio=False, thread_count=thread_count, ten_bit=ten_bit,
        )
        try:
            segmented = encode_video_segments(
                ffmpeg, ffprobe, source, temp_output, video_command, segment_count,
                faststart, include_audio, audio_bitrate, progress_callback, cancel_event,
                mono_audio=mono_audio,
            )
        except OSError as exception:
            log(f"[segments] {exception}")

    if segmented:
        returncode = 0
    else:
        if segment_count > 1 and not (cancel_event is not None and cancel_event.is_set()):
            temp_output.unlink(missing_ok=True)
            log(f"[segments] Using a single encode for {source.name}")
        returncode = run_ffmpeg_with_progress(
            command, source_duration, progress_callback, cancel_event
        ).returncode

    if (
        returncode != 0
        and decode_mode != "software"
        and not (cancel_event is not None and cancel_event.is_set())
    ):
        if temp_output.exists():
            temp_output.unlink()
        log(
            f"[retry] Hardware decode failed for {source.name}, "
            "retrying with software decode"
        )
        command = build_ffmpeg_command(
            ffmpeg,
            source,
            temp_output,
            encoder,
            faststart,
            decode_mode="software",
            target_height=target_height,
            quality=quality,
            audio_bitrate=audio_bitrate,
            include_audio=include_audio,
            thread_count=thread_count,
        )
        returncode = run_ffmpeg_with_progress(
            command, source_duration, progress_callback, cancel_event
        ).returncode

    if cancel_event is not None and cancel_event.is_set():
        temp_output.unlink(missing_ok=True)
        log(f"[aborted] Kept source: {source.name}")
        return False

    if returncode != 0:
        if temp_output.exists():
            temp_output.unlink()
        log(f"[failed] ffmpeg returned {returncode} for {source.name}")
        return False

    if not validate_video(ffprobe, temp_output):
        if temp_output.exists():
            temp_output.unlink()
        log(f"[failed] Output validation failed for {source.name}")
        return False

    if cancel_event is not None and cancel_event.is_set():
        temp_output.unlink(missing_ok=True)
        log(f"[aborted] Kept source: {source.name}")
        return False

    temp_output.replace(final_output)
    log(f"[saved] {final_output}")
    if segmented and progress_callback:
        progress_callback(1.0)

    safely_record_processed_fingerprint(
        output_dir, source, final_output, source_fingerprint
    )

    return handle_original_after_success(
        source,
        keep_original=keep_originals,
        recycle_original=recycle_originals,
    )


# The GUI code below reaches the merged conversion engine through this
# alias, which forwards attribute access to this module's globals.
class _ConversionEngine:
    def __getattr__(self, name):
        try:
            return globals()[name]
        except KeyError:
            raise AttributeError(name) from None

    def __setattr__(self, name, value):
        globals()[name] = value


converter = _ConversionEngine()

FFMPEG = converter.bundled_tool_path("ffmpeg")
FFPROBE = converter.bundled_tool_path("ffprobe")


def default_settings_path() -> Path:
    app_data = os.environ.get("APPDATA")
    base_dir = Path(app_data) if app_data else Path.home() / ".config"
    return base_dir / "H265StreamingConverter" / "settings.json"


class VideoConverterGui:
    def __init__(self, root: tk.Tk, settings_path: Path | None = None) -> None:
        self.root = root
        self.root.title("H.265 / AV1 Streaming Converter")
        self.root.geometry("780x700")
        self.root.minsize(700, 600)

        current_dir = Path.cwd()
        self.settings_path = settings_path or default_settings_path()
        settings, self.settings_warning = self._read_settings()

        encoder_choices = {"Auto", *converter.ENCODER_CHOICES}
        height_choices = {"Original", "1080p", "720p", "480p", "360p"}
        recycle_height_choices = {
            "Disabled",
            "Below 240p",
            "Below 360p",
            "Below 480p",
            "Below 720p",
            "Below 1080p",
        }
        recycle_duration_choices = {
            "Disabled",
            "Under 5 sec",
            "Under 10 sec",
            "Under 30 sec",
            "Under 1 min",
            "Under 5 min",
            "Under 10 min",
            "Under 20 min",
            "Under 30 min",
        }
        recycle_size_choices = {
            "Disabled",
            "Under 10 MB",
            "Under 50 MB",
            "Under 100 MB",
            "Under 250 MB",
            "Under 500 MB",
        }
        completion_choices = {"Do nothing", "Sleep", "Shut down"}
        quality_choices = {"High", "Balanced", "Small file", "Tiny file"}
        thread_choices = {"Auto", *[str(value) for value in range(1, (os.cpu_count() or 1) + 1)]}
        bitrate_choices = {"64 kbps", "96 kbps", "128 kbps", "160 kbps", "192 kbps", "256 kbps"}

        self.source_var = tk.StringVar(
            value=self._text_setting(settings, "source_dir", str(current_dir))
        )
        self.selected_files: tuple[Path, ...] = ()
        self.file_selection_var = tk.StringVar()
        self.output_var = tk.StringVar(
            value=self._text_setting(
                settings, "output_dir", str(current_dir / "upscaled")
            )
        )
        self.encoder_var = tk.StringVar(
            value=self._choice_setting(settings, "encoder", "Auto", encoder_choices)
        )
        self.height_var = tk.StringVar(
            value=self._choice_setting(settings, "height", "1080p", height_choices)
        )
        self.recycle_below_var = tk.StringVar(
            value=self._choice_setting(
                settings,
                "recycle_below_height",
                "Disabled",
                recycle_height_choices,
            )
        )
        self.recycle_duration_var = tk.StringVar(
            value=self._choice_setting(
                settings,
                "recycle_shorter_than",
                "Disabled",
                recycle_duration_choices,
            )
        )
        self.recycle_size_var = tk.StringVar(
            value=self._choice_setting(
                settings,
                "recycle_smaller_than",
                "Disabled",
                recycle_size_choices,
            )
        )
        self.quality_var = tk.StringVar(
            value=self._choice_setting(
                settings, "quality", "Small file", quality_choices
            )
        )
        self.thread_var = tk.StringVar(
            value=self._choice_setting(settings, "threads", "Auto", thread_choices)
        )
        self.parallel_var = tk.StringVar(
            value=self._choice_setting(
                settings, "parallel_files", "4", {str(count) for count in range(1, 9)}
            )
        )
        self.segments_var = tk.StringVar(
            value=self._choice_setting(
                settings,
                "segments",
                "Auto",
                {"Auto", *(str(count) for count in range(1, 9))},
            )
        )
        self.active_progress: dict[int, float] = {}
        self.audio_bitrate_var = tk.StringVar(
            value=self._choice_setting(
                settings, "audio_bitrate", "128 kbps", bitrate_choices
            )
        )
        self.include_audio_var = tk.BooleanVar(
            value=self._bool_setting(settings, "include_audio", True)
        )
        self.mono_audio_var = tk.BooleanVar(
            value=self._bool_setting(settings, "mono_audio", False)
        )
        self.ten_bit_var = tk.BooleanVar(
            value=self._bool_setting(settings, "ten_bit", False)
        )
        legacy_delete_originals = self._bool_setting(
            settings, "delete_originals", False
        )
        self.recycle_originals_var = tk.BooleanVar(
            value=self._bool_setting(
                settings, "recycle_originals", legacy_delete_originals
            )
        )
        self.faststart_var = tk.BooleanVar(
            value=self._bool_setting(settings, "faststart", True)
        )
        self.hardware_decode_var = tk.BooleanVar(
            value=self._bool_setting(settings, "hardware_decode", True)
        )
        self.overwrite_var = tk.BooleanVar(
            value=self._bool_setting(settings, "overwrite", False)
        )
        self.remove_duplicates_var = tk.BooleanVar(
            value=self._bool_setting(
                settings,
                "recycle_duplicates",
                self._bool_setting(settings, "remove_duplicates", False),
            )
        )
        self.open_output_var = tk.BooleanVar(
            value=self._bool_setting(settings, "open_output", False)
        )
        self.completion_action_var = tk.StringVar(
            value=self._choice_setting(
                settings, "completion_action", "Do nothing", completion_choices
            )
        )
        self.estimated_size_var = tk.StringVar(value="Estimated output: Not calculated")
        self.status_var = tk.StringVar(value="Ready")

        self.events: queue.Queue[tuple[object, ...]] = queue.Queue()
        self.cancel_event = threading.Event()
        self.running = False
        self.estimating = False
        self.pending_completion_action = "nothing"
        self.completed_output_dir = current_dir / "upscaled"
        self.controls: list[tk.Widget] = []

        self._build_window()
        if self.settings_warning:
            self._append_log(f"[settings] {self.settings_warning}")
        self.root.protocol("WM_DELETE_WINDOW", self._close_window)
        self.root.after(100, self._drain_events)
        self.root.after(150, self._start_hardware_detection)

    def _start_hardware_detection(self) -> None:
        """Probe usable encoders without freezing application startup."""
        if not self.running and not self.estimating:
            self.status_var.set("Detecting CPU, GPU, and available video encoders…")
        self._append_log("[hardware] Detecting CPU and testing HEVC encoders…")
        threading.Thread(target=self._hardware_detection_worker, daemon=True).start()

    def _hardware_detection_worker(self) -> None:
        try:
            converter.ensure_tool_available(FFMPEG)
            profile = converter.detect_optimal_settings(FFMPEG)
            self.events.put(("hardware_profile", profile, None))
        except Exception as exception:
            self.events.put(("hardware_profile", None, str(exception)))

    def _read_settings(self) -> tuple[dict[str, object], str | None]:
        if not self.settings_path.exists():
            return {}, None
        try:
            data = json.loads(self.settings_path.read_text(encoding="utf-8"))
        except (OSError, UnicodeError, json.JSONDecodeError) as exception:
            return {}, f"Could not load saved settings; defaults were used: {exception}"
        if not isinstance(data, dict):
            return {}, "Saved settings were invalid; defaults were used."
        return data, None

    @staticmethod
    def _text_setting(settings: dict[str, object], key: str, default: str) -> str:
        value = settings.get(key)
        return value if isinstance(value, str) and value.strip() else default

    @staticmethod
    def _choice_setting(
        settings: dict[str, object],
        key: str,
        default: str,
        choices: set[str],
    ) -> str:
        value = settings.get(key)
        return value if isinstance(value, str) and value in choices else default

    @staticmethod
    def _bool_setting(
        settings: dict[str, object], key: str, default: bool
    ) -> bool:
        value = settings.get(key)
        return value if isinstance(value, bool) else default

    def _save_settings(self) -> None:
        settings = {
            "version": 3,
            "source_dir": self.source_var.get(),
            "output_dir": self.output_var.get(),
            "encoder": self.encoder_var.get(),
            "height": self.height_var.get(),
            "recycle_below_height": self.recycle_below_var.get(),
            "recycle_shorter_than": self.recycle_duration_var.get(),
            "recycle_smaller_than": self.recycle_size_var.get(),
            "quality": self.quality_var.get(),
            "threads": self.thread_var.get(),
            "parallel_files": self.parallel_var.get(),
            "segments": self.segments_var.get(),
            "audio_bitrate": self.audio_bitrate_var.get(),
            "include_audio": self.include_audio_var.get(),
            "mono_audio": self.mono_audio_var.get(),
            "ten_bit": self.ten_bit_var.get(),
            "recycle_originals": self.recycle_originals_var.get(),
            "faststart": self.faststart_var.get(),
            "hardware_decode": self.hardware_decode_var.get(),
            "overwrite": self.overwrite_var.get(),
            "recycle_duplicates": self.remove_duplicates_var.get(),
            "open_output": self.open_output_var.get(),
            "completion_action": self.completion_action_var.get(),
        }
        partial_path = self.settings_path.with_suffix(".tmp")
        try:
            self.settings_path.parent.mkdir(parents=True, exist_ok=True)
            partial_path.write_text(
                json.dumps(settings, indent=2, sort_keys=True) + "\n",
                encoding="utf-8",
            )
            os.replace(partial_path, self.settings_path)
        except OSError as exception:
            with suppress(OSError):
                partial_path.unlink(missing_ok=True)
            self._append_log(f"[settings] Could not save settings: {exception}")

    def _build_window(self) -> None:
        outer = ttk.Frame(self.root, padding=14)
        outer.grid(row=0, column=0, sticky="nsew")
        self.root.rowconfigure(0, weight=1)
        self.root.columnconfigure(0, weight=1)
        outer.columnconfigure(1, weight=1)
        outer.rowconfigure(6, weight=1)

        title = ttk.Label(
            outer,
            text="H.265 / AV1 Streaming Converter",
            font=("Segoe UI", 15, "bold"),
        )
        title.grid(row=0, column=0, columnspan=3, sticky="w", pady=(0, 12))

        ttk.Label(outer, text="Source").grid(
            row=1, column=0, sticky="w", padx=(0, 8), pady=4
        )
        self.source_entry = ttk.Entry(outer, textvariable=self.source_var)
        self.source_entry.grid(row=1, column=1, sticky="ew", pady=4)
        source_actions = ttk.Frame(outer)
        source_actions.grid(row=1, column=2, padx=(8, 0), pady=4)
        source_button = ttk.Button(
            source_actions, text="Choose folder…", command=self._browse_source
        )
        source_button.grid(row=0, column=0)
        files_button = ttk.Button(
            source_actions, text="Choose files…", command=self._browse_files
        )
        files_button.grid(row=0, column=1, padx=(4, 0))

        ttk.Label(outer, text="Output folder").grid(
            row=2, column=0, sticky="w", padx=(0, 8), pady=4
        )
        output_entry = ttk.Entry(outer, textvariable=self.output_var)
        output_entry.grid(row=2, column=1, sticky="ew", pady=4)
        output_button = ttk.Button(
            outer, text="Browse…", command=self._browse_output
        )
        output_button.grid(row=2, column=2, padx=(8, 0), pady=4)

        settings = ttk.LabelFrame(outer, text="Conversion settings", padding=8)
        settings.grid(row=3, column=0, columnspan=3, sticky="ew", pady=(8, 4))
        settings.columnconfigure(1, weight=1)
        settings.columnconfigure(3, weight=1)

        ttk.Label(settings, text="Video encoder").grid(
            row=0, column=0, sticky="w", padx=(0, 8), pady=3
        )
        encoder_box = ttk.Combobox(
            settings,
            textvariable=self.encoder_var,
            values=["Auto", *converter.ENCODER_CHOICES],
            state="readonly",
            width=18,
        )
        encoder_box.grid(row=0, column=1, sticky="ew", padx=(0, 16), pady=3)

        ttk.Label(settings, text="Output height").grid(
            row=0, column=2, sticky="w", padx=(0, 8), pady=3
        )
        height_box = ttk.Combobox(
            settings,
            textvariable=self.height_var,
            values=["Original", "1080p", "720p", "480p", "360p"],
            state="readonly",
            width=12,
        )
        height_box.grid(row=0, column=3, sticky="ew", pady=3)

        ttk.Label(settings, text="Video quality").grid(
            row=1, column=0, sticky="w", padx=(0, 8), pady=3
        )
        quality_box = ttk.Combobox(
            settings,
            textvariable=self.quality_var,
            values=["High", "Balanced", "Small file", "Tiny file"],
            state="readonly",
            width=18,
        )
        quality_box.grid(row=1, column=1, sticky="ew", padx=(0, 16), pady=3)

        ttk.Label(settings, text="Audio bitrate").grid(
            row=1, column=2, sticky="w", padx=(0, 8), pady=3
        )
        self.audio_bitrate_box = ttk.Combobox(
            settings,
            textvariable=self.audio_bitrate_var,
            values=["64 kbps", "96 kbps", "128 kbps", "160 kbps", "192 kbps", "256 kbps"],
            state="readonly",
            width=12,
        )
        self.audio_bitrate_box.grid(row=1, column=3, sticky="ew", pady=3)

        ttk.Label(settings, text="CPU threads").grid(
            row=2, column=0, sticky="w", padx=(0, 8), pady=3
        )
        thread_box = ttk.Combobox(
            settings,
            textvariable=self.thread_var,
            values=["Auto", *[str(value) for value in range(1, (os.cpu_count() or 1) + 1)]],
            state="readonly",
            width=18,
        )
        thread_box.grid(row=2, column=1, sticky="ew", padx=(0, 16), pady=3)

        ttk.Label(settings, text="Recycle below height").grid(
            row=2, column=2, sticky="w", padx=(0, 8), pady=3
        )
        recycle_below_box = ttk.Combobox(
            settings,
            textvariable=self.recycle_below_var,
            values=[
                "Disabled",
                "Below 240p",
                "Below 360p",
                "Below 480p",
                "Below 720p",
                "Below 1080p",
            ],
            state="readonly",
            width=12,
        )
        recycle_below_box.grid(row=2, column=3, sticky="ew", pady=3)

        ttk.Label(settings, text="Recycle short videos").grid(
            row=3, column=0, sticky="w", padx=(0, 8), pady=3
        )
        recycle_duration_box = ttk.Combobox(
            settings,
            textvariable=self.recycle_duration_var,
            values=[
                "Disabled",
                "Under 5 sec",
                "Under 10 sec",
                "Under 30 sec",
                "Under 1 min",
                "Under 5 min",
                "Under 10 min",
                "Under 20 min",
                "Under 30 min",
            ],
            state="readonly",
            width=18,
        )
        recycle_duration_box.grid(
            row=3, column=1, sticky="ew", padx=(0, 16), pady=3
        )

        ttk.Label(settings, text="Recycle small videos").grid(
            row=3, column=2, sticky="w", padx=(0, 8), pady=3
        )
        recycle_size_box = ttk.Combobox(
            settings,
            textvariable=self.recycle_size_var,
            values=[
                "Disabled",
                "Under 10 MB",
                "Under 50 MB",
                "Under 100 MB",
                "Under 250 MB",
                "Under 500 MB",
            ],
            state="readonly",
            width=12,
        )
        recycle_size_box.grid(row=3, column=3, sticky="ew", pady=3)

        ttk.Label(settings, text="When finished").grid(
            row=4, column=0, sticky="w", padx=(0, 8), pady=3
        )
        completion_box = ttk.Combobox(
            settings,
            textvariable=self.completion_action_var,
            values=["Do nothing", "Sleep", "Shut down"],
            state="readonly",
            width=18,
        )
        completion_box.grid(row=4, column=1, sticky="ew", padx=(0, 16), pady=3)
        ttk.Label(settings, text="Files at once").grid(
            row=4, column=2, sticky="w", padx=(0, 8), pady=3
        )
        parallel_box = ttk.Combobox(
            settings,
            textvariable=self.parallel_var,
            values=tuple(range(1, 9)),
            state="readonly",
            width=12,
        )
        parallel_box.grid(row=4, column=3, sticky="ew", pady=3)
        ttk.Label(settings, text="Parallel parts per video").grid(
            row=5, column=0, sticky="w", padx=(0, 8), pady=3
        )
        ttk.Combobox(
            settings,
            textvariable=self.segments_var,
            values=("Auto", *range(1, 9)),
            state="readonly",
            width=12,
        ).grid(row=5, column=1, sticky="ew", padx=(0, 16), pady=3)

        options = ttk.Frame(outer)
        options.grid(row=4, column=0, columnspan=3, sticky="ew", pady=(8, 10))
        faststart_check = ttk.Checkbutton(
            options,
            text="Optimize MP4 for progressive streaming",
            variable=self.faststart_var,
        )
        faststart_check.grid(row=0, column=0, sticky="w")
        include_audio_check = ttk.Checkbutton(
            options,
            text="Include audio",
            variable=self.include_audio_var,
            command=self._sync_audio_state,
        )
        include_audio_check.grid(row=0, column=1, sticky="w", padx=(24, 0))
        recycle_originals_check = ttk.Checkbutton(
            options,
            text="Recycle originals after successful conversion",
            variable=self.recycle_originals_var,
        )
        recycle_originals_check.grid(row=1, column=0, sticky="w", pady=(4, 0))
        overwrite_check = ttk.Checkbutton(
            options,
            text="Replace existing output files",
            variable=self.overwrite_var,
        )
        overwrite_check.grid(row=1, column=1, sticky="w", padx=(24, 0), pady=(4, 0))
        open_output_check = ttk.Checkbutton(
            options,
            text="Open output folder when finished",
            variable=self.open_output_var,
        )
        open_output_check.grid(row=2, column=1, sticky="w", padx=(24, 0), pady=(4, 0))
        hardware_decode_check = ttk.Checkbutton(
            options,
            text="Use hardware decoding when available",
            variable=self.hardware_decode_var,
        )
        hardware_decode_check.grid(
            row=2, column=0, sticky="w", pady=(4, 0)
        )
        remove_duplicates_check = ttk.Checkbutton(
            options,
            text="Recycle duplicates with matching length, resolution, and encoding",
            variable=self.remove_duplicates_var,
        )
        remove_duplicates_check.grid(
            row=3, column=0, columnspan=2, sticky="w", pady=(4, 0)
        )
        ten_bit_check = ttk.Checkbutton(
            options,
            text="Encode video in 10-bit",
            variable=self.ten_bit_var,
        )
        ten_bit_check.grid(row=4, column=0, sticky="w", pady=(4, 0))
        self.mono_audio_check = ttk.Checkbutton(
            options,
            text="Downmix audio to mono",
            variable=self.mono_audio_var,
        )
        self.mono_audio_check.grid(row=4, column=1, sticky="w", padx=(24, 0), pady=(4, 0))

        actions = ttk.Frame(outer)
        actions.grid(row=5, column=0, columnspan=3, sticky="ew", pady=(0, 10))
        actions.columnconfigure(1, weight=1)
        self.start_button = ttk.Button(
            actions, text="Start conversion", command=self._start_conversion
        )
        self.start_button.grid(row=0, column=0, sticky="ew", padx=(0, 12))
        self.abort_button = ttk.Button(
            actions,
            text="Abort",
            command=self._abort_conversion,
            state=tk.DISABLED,
        )
        self.abort_button.grid(
            row=1, column=0, sticky="ew", padx=(0, 12), pady=(5, 0)
        )
        ttk.Label(actions, text="Overall").grid(row=0, column=1, sticky="w")
        self.progress = ttk.Progressbar(actions, mode="determinate")
        self.progress.grid(row=0, column=2, sticky="ew", padx=(8, 0))
        actions.columnconfigure(2, weight=1)
        ttk.Label(actions, text="Active files").grid(
            row=1, column=1, sticky="w", pady=(5, 0)
        )
        self.file_progress = ttk.Progressbar(
            actions, mode="determinate", maximum=100
        )
        self.file_progress.grid(
            row=1, column=2, sticky="ew", padx=(8, 0), pady=(5, 0)
        )
        self.estimate_button = ttk.Button(
            actions, text="Estimate size", command=self._start_estimate
        )
        self.estimate_button.grid(
            row=2, column=0, sticky="ew", padx=(0, 12), pady=(5, 0)
        )
        ttk.Label(actions, textvariable=self.estimated_size_var).grid(
            row=2, column=1, columnspan=2, sticky="w", pady=(5, 0)
        )
        self.normalize_button = ttk.Button(
            actions,
            text="Recycle filename matches",
            command=self._start_filename_cleanup,
        )
        self.normalize_button.grid(
            row=3, column=0, sticky="ew", padx=(0, 12), pady=(5, 0)
        )
        ttk.Label(
            actions,
            text="Compare normalized names without renaming any files",
        ).grid(row=3, column=1, columnspan=2, sticky="w", pady=(5, 0))

        log_frame = ttk.LabelFrame(outer, text="Activity", padding=6)
        log_frame.grid(row=6, column=0, columnspan=3, sticky="nsew")
        log_frame.rowconfigure(0, weight=1)
        log_frame.columnconfigure(0, weight=1)
        self.log_text = scrolledtext.ScrolledText(
            log_frame,
            height=12,
            wrap=tk.WORD,
            state=tk.DISABLED,
            font=("Consolas", 9),
        )
        self.log_text.grid(row=0, column=0, sticky="nsew")

        ttk.Label(outer, textvariable=self.status_var).grid(
            row=7, column=0, columnspan=3, sticky="w", pady=(8, 0)
        )

        self.controls.extend(
            [
                source_button,
                files_button,
                output_entry,
                output_button,
                encoder_box,
                height_box,
                quality_box,
                thread_box,
                recycle_below_box,
                recycle_duration_box,
                recycle_size_box,
                completion_box,
                parallel_box,
                self.audio_bitrate_box,
                faststart_check,
                include_audio_check,
                recycle_originals_check,
                overwrite_check,
                hardware_decode_check,
                open_output_check,
                remove_duplicates_check,
                ten_bit_check,
                self.mono_audio_check,
            ]
        )

    def _browse_source(self) -> None:
        selected = filedialog.askdirectory(
            title="Choose source folder",
            initialdir=self._existing_folder(self.source_var.get()),
        )
        if selected:
            self.selected_files = ()
            self.source_var.set(selected)
            self._sync_source_state(True)
            self.estimated_size_var.set("Estimated output: Not calculated")
            current_output = Path(self.output_var.get()).expanduser()
            if current_output == Path.cwd() / "upscaled":
                self.output_var.set(str(Path(selected) / "upscaled"))

    def _browse_files(self) -> None:
        initial_folder = (
            str(self.selected_files[0].parent)
            if self.selected_files
            else self.source_var.get()
        )
        video_patterns = tuple(f"*{ext}" for ext in sorted(converter.VIDEO_EXTENSIONS))
        selected = filedialog.askopenfilenames(
            parent=self.root,
            title="Choose source videos",
            initialdir=self._existing_folder(initial_folder),
            filetypes=[
                ("Video files", video_patterns),
                ("All files", "*"),
            ],
        )
        if selected:
            self.selected_files = tuple(
                dict.fromkeys(Path(name).resolve() for name in selected)
            )
            count = len(self.selected_files)
            self.file_selection_var.set(
                self.selected_files[0].name if count == 1 else f"{count} videos selected"
            )
            self._sync_source_state(True)
            self.estimated_size_var.set("Estimated output: Not calculated")

    def _sync_source_state(self, enabled: bool) -> None:
        if self.selected_files:
            self.source_entry.configure(textvariable=self.file_selection_var)
            self.source_entry.configure(state="readonly" if enabled else tk.DISABLED)
        else:
            self.source_entry.configure(textvariable=self.source_var)
            self.source_entry.configure(state=tk.NORMAL if enabled else tk.DISABLED)
        self.normalize_button.configure(
            state=tk.NORMAL if enabled and not self.selected_files else tk.DISABLED
        )

    @staticmethod
    def _get_sources(
        source_dir: Path, output_dir: Path, selected_files: tuple[Path, ...]
    ) -> list[Path]:
        if not selected_files:
            return converter.get_source_files(source_dir, output_dir)
        destinations: set[str] = set()
        for source in selected_files:
            if not converter.is_video_file(source):
                raise ValueError(f"Missing or unsupported video: {source}")
            if source.parent == output_dir:
                raise ValueError(
                    f"Choose an output folder different from the folder containing {source.name}."
                )
            destination = converter.build_output_path(source, output_dir).name.casefold()
            if destination in destinations:
                raise ValueError(f"Multiple selected videos would write to {destination}.")
            destinations.add(destination)
        return list(selected_files)

    def _browse_output(self) -> None:
        selected = filedialog.askdirectory(
            title="Choose output folder",
            initialdir=self._existing_folder(self.output_var.get()),
            mustexist=False,
        )
        if selected:
            self.output_var.set(selected)

    @staticmethod
    def _existing_folder(value: str) -> str:
        path = Path(value).expanduser()
        if path.is_dir():
            return str(path)
        if path.parent.is_dir():
            return str(path.parent)
        return str(Path.cwd())

    def _selected_recycle_limits(self) -> tuple[int | None, float | None, int | None]:
        height_text = self.recycle_below_var.get()
        minimum_height = (
            None if height_text == "Disabled" else int(height_text.split()[1][:-1])
        )
        minimum_duration = {
            "Disabled": None,
            "Under 5 sec": 5.0,
            "Under 10 sec": 10.0,
            "Under 30 sec": 30.0,
            "Under 1 min": 60.0,
            "Under 5 min": 300.0,
            "Under 10 min": 600.0,
            "Under 20 min": 1200.0,
            "Under 30 min": 1800.0,
        }[self.recycle_duration_var.get()]
        size_text = self.recycle_size_var.get()
        minimum_size_bytes = (
            None
            if size_text == "Disabled"
            else int(size_text.split()[1]) * 1024 * 1024
        )
        return minimum_height, minimum_duration, minimum_size_bytes

    def _selected_encoding_values(self) -> tuple[int | None, str, int, bool]:
        height_text = self.height_var.get()
        target_height = None if height_text == "Original" else int(height_text[:-1])
        quality = {
            "High": "high",
            "Balanced": "balanced",
            "Small file": "small",
            "Tiny file": "tiny",
        }[self.quality_var.get()]
        audio_bitrate = int(self.audio_bitrate_var.get().split()[0])
        return target_height, quality, audio_bitrate, self.include_audio_var.get()

    def _start_estimate(self) -> None:
        if self.running or self.estimating:
            return

        source_dir = Path(self.source_var.get().strip()).expanduser().resolve()
        output_dir = Path(self.output_var.get().strip()).expanduser().resolve()
        if not self.selected_files and not source_dir.is_dir():
            messagebox.showerror("Invalid source", "Choose an existing source folder.")
            return
        if not self.selected_files and source_dir == output_dir:
            messagebox.showerror(
                "Invalid output",
                "The output folder must be different from the source folder.",
            )
            return

        target_height, quality, audio_bitrate, include_audio = (
            self._selected_encoding_values()
        )
        minimum_height, minimum_duration, minimum_size_bytes = (
            self._selected_recycle_limits()
        )
        self.estimating = True
        self.estimated_size_var.set("Estimated output: Scanning…")
        self.status_var.set("Estimating output size…")
        self._set_controls_enabled(False)
        threading.Thread(
            target=self._estimate_worker,
            args=(
                source_dir,
                output_dir,
                target_height,
                quality,
                audio_bitrate,
                include_audio,
                minimum_height,
                minimum_duration,
                minimum_size_bytes,
                self.remove_duplicates_var.get(),
                self.selected_files,
            ),
            daemon=True,
        ).start()

    def _estimate_worker(
        self,
        source_dir: Path,
        output_dir: Path,
        target_height: int | None,
        quality: str,
        audio_bitrate: int,
        include_audio: bool,
        minimum_height: int | None,
        minimum_duration: float | None,
        minimum_size_bytes: int | None,
        remove_duplicates: bool,
        selected_files: tuple[Path, ...] = (),
    ) -> None:
        error: str | None = None
        estimate = 0
        eligible_count = 0
        excluded_count = 0
        fallback_count = 0
        try:
            converter.ensure_tool_available(FFPROBE)
            self.events.put(("status", "Scanning source videos for size estimate…"))
            sources = self._get_sources(source_dir, output_dir, selected_files)
            source_count = len(sources)
            # Probe metadata in parallel; each ffprobe call is a separate process.
            if sources:
                with ThreadPoolExecutor(
                    max_workers=min(8, len(sources))
                ) as metadata_pool:
                    metadata_cache = dict(
                        zip(
                            sources,
                            metadata_pool.map(
                                lambda source: converter.get_video_metadata(
                                    FFPROBE, source
                                ),
                                sources,
                            ),
                        )
                    )
            else:
                metadata_cache = {}
            if remove_duplicates:
                self.events.put(("status", "Comparing possible duplicate videos…"))
                sources, _deletions = converter.plan_media_duplicate_cleanup(
                    FFPROBE,
                    sources,
                    log_warnings=False,
                    metadata_cache=metadata_cache,
                )
            self.events.put(("status", "Checking active recycle filters…"))
            eligible_sources = [
                source
                for source in sources
                if not converter.get_recycle_reasons(
                    FFPROBE,
                    source,
                    minimum_height=minimum_height,
                    minimum_duration=minimum_duration,
                    minimum_size_bytes=minimum_size_bytes,
                    log_warnings=False,
                    metadata_cache=metadata_cache,
                )
            ]
            eligible_count = len(eligible_sources)
            excluded_count = source_count - eligible_count
            estimate, fallback_count = converter.estimate_output_size(
                FFPROBE,
                eligible_sources,
                target_height,
                quality,
                audio_bitrate,
                include_audio,
                metadata_cache=metadata_cache,
            )
        except (FileNotFoundError, OSError, RuntimeError, ValueError) as exception:
            error = str(exception)
        except Exception as exception:
            error = f"Unexpected error: {exception}"
        self.events.put(
            (
                "estimate_finished",
                estimate,
                eligible_count,
                excluded_count,
                fallback_count,
                error,
            )
        )

    def _start_conversion(self) -> None:
        if self.running or self.estimating:
            return

        source_dir = Path(self.source_var.get().strip()).expanduser().resolve()
        output_dir = Path(self.output_var.get().strip()).expanduser().resolve()
        if not self.selected_files and not source_dir.is_dir():
            messagebox.showerror("Invalid source", "Choose an existing source folder.")
            return
        if not self.selected_files and source_dir == output_dir:
            messagebox.showerror(
                "Invalid output",
                "The output folder must be different from the source folder.",
            )
            return

        requested_encoder = self.encoder_var.get()
        target_height, quality, audio_bitrate, include_audio = (
            self._selected_encoding_values()
        )
        minimum_height, minimum_duration, minimum_size_bytes = (
            self._selected_recycle_limits()
        )
        completion_action = {
            "Do nothing": "nothing",
            "Sleep": "sleep",
            "Shut down": "shutdown",
        }[self.completion_action_var.get()]

        confirmations: list[str] = []
        if minimum_height:
            confirmations.append(f"• Recycle videos below {minimum_height}p")
        if minimum_duration:
            confirmations.append(f"• Recycle videos shorter than {minimum_duration:g}s")
        if minimum_size_bytes:
            confirmations.append(
                f"• Recycle videos smaller than "
                f"{converter.format_byte_size(minimum_size_bytes)}"
            )
        if self.recycle_originals_var.get():
            confirmations.append("• Recycle originals after successful conversion")
        if self.remove_duplicates_var.get():
            confirmations.append(
                "• Recycle duplicates with matching length, resolution, and encoding"
            )
        if completion_action == "sleep":
            confirmations.append("• Put the computer to sleep after full success")
        elif completion_action == "shutdown":
            confirmations.append(
                "• Shut down the computer 60 seconds after full success"
            )
        if confirmations and not messagebox.askyesno(
            "Confirm conversion actions",
            "Start with these actions enabled?\n\n" + "\n".join(confirmations),
            icon="warning",
        ):
            return

        self._save_settings()
        self.running = True
        self.cancel_event.clear()
        self.completed_output_dir = output_dir
        self.pending_completion_action = completion_action
        self.progress.configure(value=0, maximum=1)
        self.active_progress.clear()
        self.file_progress.configure(value=0)
        self.status_var.set("Checking source videos…")
        self._set_controls_enabled(False)
        self.abort_button.configure(state=tk.NORMAL)
        self._append_log("Starting conversion…")

        thread_text = self.thread_var.get()
        thread_count = None if thread_text == "Auto" else int(thread_text)
        segments_text = self.segments_var.get()
        segment_count = None if segments_text == "Auto" else int(segments_text)
        worker = threading.Thread(
            target=self._conversion_worker,
            args=(
                source_dir,
                output_dir,
                None if requested_encoder == "Auto" else requested_encoder,
                not self.recycle_originals_var.get(),
                self.faststart_var.get(),
                target_height,
                minimum_height,
                minimum_duration,
                minimum_size_bytes,
                quality,
                audio_bitrate,
                include_audio,
                self.overwrite_var.get(),
                thread_count,
                self.hardware_decode_var.get(),
                self.recycle_originals_var.get(),
                self.remove_duplicates_var.get(),
                self.cancel_event,
                self.selected_files,
                int(self.parallel_var.get()),
                segment_count,
                self.ten_bit_var.get(),
                self.mono_audio_var.get(),
            ),
            daemon=True,
        )
        worker.start()

    def _start_filename_cleanup(self) -> None:
        if self.running or self.estimating or self.selected_files:
            return
        source_dir = Path(self.source_var.get().strip()).expanduser().resolve()
        output_dir = Path(self.output_var.get().strip()).expanduser().resolve()
        if not source_dir.is_dir() or not output_dir.is_dir():
            messagebox.showerror(
                "Invalid folders", "Choose existing source and output folders."
            )
            return
        if source_dir == output_dir:
            messagebox.showerror(
                "Invalid output", "The output folder must differ from the source folder."
            )
            return
        if not messagebox.askyesno(
            "Confirm filename cleanup",
            "Compare normalized video names and move matching source videos "
            "to the Recycle Bin?\n\nNo filenames will be changed.",
            icon="warning",
        ):
            return
        self.running = True
        self.status_var.set("Normalizing filenames…")
        self._set_controls_enabled(False)
        self._append_log("Starting filename cleanup…")
        threading.Thread(
            target=self._filename_cleanup_worker,
            args=(source_dir, output_dir),
            daemon=True,
        ).start()

    def _filename_cleanup_worker(self, source_dir: Path, output_dir: Path) -> None:
        previous_log = converter.log
        converter.log = lambda message: self.events.put(("log", str(message)))
        try:
            result = converter.recycle_source_matches_by_normalized_name(
                source_dir, output_dir
            )
            self.events.put(("cleanup_finished", *result, None))
        except Exception as exception:
            self.events.put(("cleanup_finished", 0, 0, str(exception)))
        finally:
            converter.log = previous_log

    def _conversion_worker(
        self,
        source_dir: Path,
        output_dir: Path,
        requested_encoder: str | None,
        keep_originals: bool,
        faststart: bool,
        target_height: int | None,
        minimum_height: int | None,
        minimum_duration: float | None,
        minimum_size_bytes: int | None,
        quality: str,
        audio_bitrate: int,
        include_audio: bool,
        overwrite_existing: bool,
        thread_count: int | None,
        hardware_decode: bool,
        recycle_originals: bool,
        remove_duplicates: bool,
        cancel_event: threading.Event,
        selected_files: tuple[Path, ...] = (),
        parallel_files: int = 4,
        segment_count: int | None = None,
        ten_bit: bool = False,
        mono_audio: bool = False,
    ) -> None:
        previous_log = converter.log
        converter.log = lambda message: self.events.put(("log", str(message)))
        successes = 0
        recycled = 0
        duplicates_deleted = 0
        renamed = 0
        failures = 0
        error: str | None = None

        try:
            if not selected_files and source_dir.resolve() == output_dir.resolve():
                raise ValueError(
                    "The output folder must be different from the source folder."
                )
            self.events.put(("status", "Checking FFmpeg and FFprobe…"))
            converter.ensure_tool_available(FFMPEG)
            converter.ensure_tool_available(FFPROBE)
            self.events.put(("status", "Checking source videos…"))
            sources = self._get_sources(source_dir, output_dir, selected_files)
            if cancel_event.is_set():
                pass
            elif not sources:
                error = "No supported video files were found in the source folder."
            else:
                if remove_duplicates:
                    self.events.put(("status", "Comparing source duplicates…"))
                    sources, duplicates_deleted, duplicate_failures = (
                        converter.remove_media_duplicate_sources(
                            FFPROBE,
                            sources,
                            cancel_event=cancel_event,
                        )
                    )
                    failures += duplicate_failures
                encoder = None
                encoder_lock = threading.Lock()
                destinations = {
                    converter.build_output_path(
                        source, output_dir, converter.target_codec(requested_encoder)
                    ).resolve()
                    for source in sources
                }
                resolved_sources = {source.resolve() for source in sources}
                if min(len(destinations), len(resolved_sources)) < len(sources):
                    converter.log("[batch] Shared file paths require one conversion at a time.")
                    parallel_files = 1
                if segment_count is None:
                    segment_count = 2 if len(sources) == 1 else 1
                if segment_count > 1:
                    parallel_files = 1
                    converter.log("[batch] Parallel parts enabled. Processing one video at a time.")
                self.events.put(("progress", 0, max(len(sources), 1)))

                def convert_source(index: int, source: Path) -> tuple[int, int, int]:
                    nonlocal encoder
                    if cancel_event.is_set():
                        return 0, 0, 0
                    self.events.put(("file_progress", index, 0.0))
                    converter.log(f"[start {index}/{len(sources)}] {source.name}")
                    remaining, recycled_count, recycle_failures = (
                        converter.recycle_files_below_limits(
                            FFPROBE,
                            [source],
                            minimum_height=minimum_height,
                            minimum_duration=minimum_duration,
                            minimum_size_bytes=minimum_size_bytes,
                            cancel_event=cancel_event,
                        )
                    )
                    if not remaining or cancel_event.is_set():
                        return 0, recycled_count, recycle_failures
                    with encoder_lock:
                        if cancel_event.is_set():
                            return 0, recycled_count, recycle_failures
                        if encoder is None:
                            output_dir.mkdir(parents=True, exist_ok=True)
                            encoder = converter.select_encoder(FFMPEG, requested_encoder)
                            converter.log(f"Using encoder: {encoder}")
                    try:
                        converted = converter.process_file(
                            FFMPEG,
                            FFPROBE,
                            encoder,
                            source,
                            output_dir,
                            keep_originals,
                            faststart,
                            target_height=target_height,
                            quality=quality,
                            audio_bitrate=audio_bitrate,
                            include_audio=include_audio,
                            overwrite_existing=overwrite_existing,
                            progress_callback=lambda value: self.events.put(
                                ("file_progress", index, value)
                            ),
                            thread_count=thread_count,
                            segment_count=segment_count,
                            cancel_event=cancel_event,
                            hardware_decode=hardware_decode,
                            recycle_originals=recycle_originals,
                            ten_bit=ten_bit,
                            mono_audio=mono_audio,
                        )
                    finally:
                        if cancel_event.is_set():
                            cleanup_ok = converter.cleanup_aborted_outputs(
                                source,
                                output_dir,
                                # process_file publishes a final output only after validation.
                                final_existed_before=True,
                                codec=converter.target_codec(encoder),
                            )
                            if not cleanup_ok:
                                recycle_failures += 1
                    failed = not converted and not cancel_event.is_set()
                    return int(converted), recycled_count, recycle_failures + int(failed)

                if sources and not cancel_event.is_set():
                    worker_count = min(parallel_files, len(sources))
                    self.events.put(("status", f"Converting up to {worker_count} file(s) at once…"))
                    with ThreadPoolExecutor(max_workers=worker_count) as pool:
                        jobs = {
                            pool.submit(convert_source, index, source): (index, source)
                            for index, source in enumerate(sources, 1)
                        }
                        for completed, job in enumerate(as_completed(jobs), 1):
                            index, source = jobs[job]
                            self.events.put(("file_progress", index, None))
                            try:
                                converted, recycled_count, failed = job.result()
                            except Exception as exception:
                                converter.log(f"[failed] {source.name}: {exception}")
                                failures += 1
                            else:
                                successes += converted
                                recycled += recycled_count
                                failures += failed
                            if not cancel_event.is_set():
                                self.events.put(("progress", completed, len(sources)))
        except (FileNotFoundError, OSError, RuntimeError, ValueError) as exception:
            error = str(exception)
        except Exception as exception:
            error = f"Unexpected error: {exception}"
        finally:
            converter.log = previous_log
            self.events.put(
                (
                    "finished",
                    successes,
                    recycled,
                    duplicates_deleted,
                    renamed,
                    failures,
                    error,
                    cancel_event.is_set(),
                )
            )

    def _drain_events(self) -> None:
        log_lines: list[str] = []
        next_poll_ms = 10
        try:
            # Yield to Tk between batches so a burst of worker events cannot
            # monopolize the event loop.
            for _ in range(200):
                event = self.events.get_nowait()
                kind = event[0]
                if kind == "log":
                    log_lines.append(str(event[1]).rstrip())
                    continue
                if log_lines:
                    self._append_log("\n".join(log_lines))
                    log_lines.clear()
                if kind == "hardware_profile":
                    profile = event[1]
                    error = event[2]
                    if error is not None:
                        self._append_log(f"[hardware] Detection failed: {error}")
                        if not self.running and not self.estimating:
                            self.status_var.set("Ready — hardware detection unavailable")
                    elif isinstance(profile, dict):
                        encoder = str(profile["encoder"])
                        cpu_count = int(profile["logical_cpus"])
                        mode = (
                            "hardware encoding"
                            if bool(profile["hardware_encoding"])
                            else "CPU encoding"
                        )
                        self._append_log(
                            f"[hardware] Auto detected {encoder} ({mode}) "
                            f"with {cpu_count} logical CPU(s)"
                        )
                        if not self.running and not self.estimating:
                            if self.encoder_var.get() == "Auto":
                                self.status_var.set(f"Ready — Auto detected {encoder}")
                            else:
                                self.status_var.set("Ready")
                elif kind == "status":
                    self.status_var.set(str(event[1]))
                elif kind == "progress":
                    self.progress.configure(value=int(event[1]), maximum=int(event[2]))
                elif kind == "file_progress":
                    index = int(event[1])
                    if event[2] is None:
                        self.active_progress.pop(index, None)
                    else:
                        self.active_progress[index] = float(event[2])
                    average = sum(self.active_progress.values()) / max(
                        len(self.active_progress), 1
                    )
                    self.file_progress.configure(value=100 * average)
                elif kind == "estimate_finished":
                    self._finish_estimate(
                        int(event[1]),
                        int(event[2]),
                        int(event[3]),
                        int(event[4]),
                        event[5],
                    )
                elif kind == "cleanup_finished":
                    self._finish_filename_cleanup(
                        int(event[1]), int(event[2]), event[3]
                    )
                elif kind == "finished":
                    self._finish_conversion(
                        int(event[1]),
                        int(event[2]),
                        int(event[3]),
                        int(event[4]),
                        int(event[5]),
                        event[6],
                        bool(event[7]),
                    )
        except queue.Empty:
            next_poll_ms = 100
        finally:
            if log_lines:
                self._append_log("\n".join(log_lines))
            self.root.after(next_poll_ms, self._drain_events)

    def _finish_estimate(
        self,
        estimated_bytes: int,
        eligible_count: int,
        excluded_count: int,
        fallback_count: int,
        error: object,
    ) -> None:
        self.estimating = False
        self._set_controls_enabled(True)
        if error:
            self.estimated_size_var.set("Estimated output: Unavailable")
            self.status_var.set("Estimate failed")
            messagebox.showerror("Estimate failed", str(error))
            return

        estimate = converter.format_byte_size(estimated_bytes)
        approximate = " (approximate)" if fallback_count else ""
        self.estimated_size_var.set(
            f"Estimated output: {estimate} for {eligible_count} file(s){approximate}"
        )
        self.status_var.set(
            f"Estimate ready: {eligible_count} included, {excluded_count} filtered"
        )
        self._append_log(
            f"[estimate] {estimate} for {eligible_count} file(s); "
            f"{excluded_count} would be removed by the active pre-processing options."
        )

    def _finish_conversion(
        self,
        successes: int,
        recycled: int,
        duplicates_deleted: int,
        renamed: int,
        failures: int,
        error: object,
        aborted: bool,
    ) -> None:
        self.running = False
        self._set_controls_enabled(True)
        self.abort_button.configure(state=tk.DISABLED)
        if aborted:
            summary = (
                f"Aborted. Completed: {successes}, Duplicates recycled: "
                f"{duplicates_deleted}, Renamed: {renamed}, Recycled: {recycled}, "
                f"Failed: {failures}"
            )
            self.status_var.set(summary)
            self._append_log(summary)
            messagebox.showinfo("Conversion aborted", summary)
            return
        if error:
            self.status_var.set("Stopped")
            self._append_log(f"[error] {error}")
            messagebox.showerror("Conversion stopped", str(error))
            return

        summary = (
            f"Finished. Success: {successes}, Duplicates recycled: "
            f"{duplicates_deleted}, Renamed: {renamed}, Recycled: {recycled}, "
            f"Failed: {failures}"
        )
        self.status_var.set(summary)
        self._append_log(summary)
        if successes and self.open_output_var.get():
            try:
                os.startfile(self.completed_output_dir)
            except OSError as exception:
                self._append_log(f"[warning] Could not open output folder: {exception}")
        if failures:
            messagebox.showwarning("Conversion finished", summary)
        else:
            messagebox.showinfo("Conversion finished", summary)
            if successes > 0 and self.pending_completion_action != "nothing":
                self.root.after(250, self._run_completion_action)

    def _finish_filename_cleanup(
        self, recycled: int, failures: int, error: object
    ) -> None:
        self.running = False
        self._set_controls_enabled(True)
        if error:
            self.status_var.set("Filename cleanup failed")
            messagebox.showerror("Filename cleanup failed", str(error))
            return
        summary = (
            f"Filename matching finished. Source matches recycled: {recycled}, "
            f"Failed: {failures}"
        )
        self.status_var.set(summary)
        self._append_log(summary)
        if failures:
            messagebox.showwarning("Filename cleanup finished", summary)
        else:
            messagebox.showinfo("Filename cleanup finished", summary)

    def _run_completion_action(self) -> None:
        action = self.pending_completion_action
        self.pending_completion_action = "nothing"
        try:
            converter.perform_completion_action(action)
        except (OSError, ValueError) as exception:
            self._append_log(f"[completion failed] {exception}")
            messagebox.showerror("Completion action failed", str(exception))
            return
        if action == "shutdown":
            self._append_log(
                "[completion] Shutdown scheduled in 60 seconds; "
                "run 'shutdown /a' to cancel."
            )
        elif action == "sleep":
            self._append_log("[completion] Computer resumed from sleep.")

    def _set_controls_enabled(self, enabled: bool) -> None:
        state = tk.NORMAL if enabled else tk.DISABLED
        for control in self.controls:
            if isinstance(control, ttk.Combobox):
                control.configure(state="readonly" if enabled else tk.DISABLED)
            else:
                control.configure(state=state)
        self.start_button.configure(state=state)
        self.estimate_button.configure(state=state)
        self._sync_source_state(enabled)
        self._sync_audio_state()

    def _sync_audio_state(self) -> None:
        enabled = (
            self.include_audio_var.get() and not self.running and not self.estimating
        )
        self.audio_bitrate_box.configure(state="readonly" if enabled else tk.DISABLED)
        self.mono_audio_check.configure(state="normal" if enabled else tk.DISABLED)

    def _abort_conversion(self) -> None:
        if not self.running or self.cancel_event.is_set():
            return
        self.cancel_event.set()
        self.abort_button.configure(state=tk.DISABLED)
        self.status_var.set("Aborting active conversions…")
        self._append_log("[abort] Stopping active conversions and cancelling remaining files…")

    def _append_log(self, message: str) -> None:
        self.log_text.configure(state=tk.NORMAL)
        self.log_text.insert(tk.END, message.rstrip() + "\n")
        self.log_text.see(tk.END)
        self.log_text.configure(state=tk.DISABLED)

    def _close_window(self) -> None:
        if self.running or self.estimating:
            messagebox.showwarning(
                "Work in progress",
                "Wait for the estimate, or use Abort to stop a running conversion.",
            )
            return
        self._save_settings()
        self.root.destroy()


def main() -> None:
    root = tk.Tk()
    VideoConverterGui(root)
    root.mainloop()


if __name__ == "__main__":
    main()
