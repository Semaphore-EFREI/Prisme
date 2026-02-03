#!/usr/bin/env python3
"""
Beacon Provisioning Script

Generates unique keys for a beacon, compiles the firmware with those keys,
flashes it to the ESP32, and registers the beacon with the server.

Usage:
    python3 provision_beacon.py [--port /dev/ttyUSB0] [--classroom UUID] [--no-flash]
"""

import argparse
import base64
import json
import os
import secrets
import subprocess
import sys
import uuid
from datetime import datetime
from pathlib import Path
from pprint import pprint

# ============================================================================
# Configuration
# ============================================================================

API_BASE_URL = "https://semaphore.deway.fr" 
AUTH_ENDPOINT = "/auth/login"
BEACON_ENDPOINT = "/beacon"

# Dev credentials
DEV_EMAIL = "dev@semaphore.fr"
DEV_PASSWORD = "dev-password"

PROGRAM_VERSION = "v1.0"
DEFAULT_PORT = "/dev/ttyACM0"
PROJECT_DIR = Path(__file__).parent.resolve()

# ESP-IDF path (set via environment or default)
IDF_PATH = os.environ.get("IDF_PATH", "/opt/esp-idf")


def run_idf_command(args: list, extra_env: dict = None, cwd: Path = None) -> subprocess.CompletedProcess:
    """Run an idf.py command with ESP-IDF environment sourced."""
    if cwd is None:
        cwd = PROJECT_DIR
    
    # Merge extra environment variables
    env = os.environ.copy()
    if extra_env:
        env.update(extra_env)
    
    # Build command that sources export.sh then runs idf.py
    cmd_str = f". {IDF_PATH}/export.sh && idf.py {' '.join(args)}"
    
    return subprocess.run(
        ["bash", "-c", cmd_str],
        cwd=cwd,
        env=env,
        check=True
    )

# ============================================================================
# Key Generation
# ============================================================================

def generate_keys():
    """Generate random cryptographic keys for the beacon."""
    return {
        "cmac_key": secrets.token_bytes(16),      # 128-bit CMAC key
        "totp_key": secrets.token_bytes(16),      # 128-bit TOTP key
        "beacon_id": secrets.token_bytes(8),      # 64-bit beacon ID
    }


def bytes_to_cmake_hex(data: bytes) -> str:
    """Convert bytes to CMake hex format: 0x01,0x02,0x03,..."""
    return ",".join(f"0x{b:02x}" for b in data)


def bytes_to_base64(data: bytes) -> str:
    """Convert bytes to base64 string."""
    return base64.b64encode(data).decode('ascii')

def bytes_to_hex_string(data: bytes) -> str:
    """Convert bytes to hex string."""
    return data.hex()

# ============================================================================
# Beacon Configuration
# ============================================================================

def generate_beacon_config(classroom_id: str = None, serial_number: int = None) -> dict:
    """Generate a complete beacon configuration (ID will be assigned by server)."""
    keys = generate_keys()
    
    # Generate unique identifiers
    if serial_number is None:
        serial_number = secrets.randbelow(100000)
    if classroom_id is None:
        classroom_id = str(uuid.uuid4())
    
    config = {
        # "id" will be set by the server response
        "serialNumber": serial_number,
        "signatureKey": bytes_to_base64(keys["cmac_key"]),
        "totpKey": bytes_to_base64(keys["totp_key"]),
        "classroom": classroom_id,
        "programVersion": PROGRAM_VERSION,
        # Internal fields (not sent to server)
        "_beaconId": base64.b64encode(keys["beacon_id"]).decode('ascii'),
        "_createdAt": datetime.utcnow().isoformat() + "Z",
        # Internal use - hex format for CMake
        "_cmake": {
            "CMAC_KEY": bytes_to_cmake_hex(keys["cmac_key"]),
            "TOTP_KEY": bytes_to_cmake_hex(keys["totp_key"]),
            "BEACON_ID": bytes_to_cmake_hex(keys["beacon_id"]),
            "SERIAL_NUMBER": str(serial_number),
        },
        # Raw formats for debugging/verification
        "_hex": {
            "cmac_key": bytes_to_hex_string(keys["cmac_key"]),
            "totp_key": bytes_to_hex_string(keys["totp_key"]),
            "beacon_id": bytes_to_hex_string(keys["beacon_id"]),
        },
    }
    
    return config


def save_config(config: dict, output_path: Path):
    """Save configuration to JSON file."""
    # Create a clean version without internal fields for the server
    server_config = {k: v for k, v in config.items() if not k.startswith('_')}
    
    with open(output_path, 'w') as f:
        json.dump(config, f, indent=2)
    
    print(f"Configuration saved to: {output_path}")
    return server_config

# ============================================================================
# Build and Flash
# ============================================================================

def build_firmware(config: dict, clean: bool = True) -> bool:
    """Build the firmware with the beacon's keys."""
    cmake_keys = config["_cmake"]
    
    # Set environment variables for the build
    extra_env = {
        "CMAC_KEY": cmake_keys["CMAC_KEY"],
        "TOTP_KEY": cmake_keys["TOTP_KEY"],
        "BEACON_ID": cmake_keys["BEACON_ID"],
        "SERIAL_NUMBER": cmake_keys["SERIAL_NUMBER"],
    }
    
    print("\n" + "=" * 60)
    print("Building firmware with keys:")
    print(f"  CMAC_KEY:      {cmake_keys['CMAC_KEY'][:40]}...")
    print(f"  TOTP_KEY:      {cmake_keys['TOTP_KEY'][:40]}...")
    print(f"  BEACON_ID:     {cmake_keys['BEACON_ID']}")
    print(f"  SERIAL_NUMBER: {cmake_keys['SERIAL_NUMBER']}")
    print("=" * 60 + "\n")
    
    try:
        # Clean build if requested
        if clean:
            print("Cleaning previous build...")
            run_idf_command(["fullclean"], extra_env=extra_env)
        
        # Build
        print("Building firmware...")
        run_idf_command(["build"], extra_env=extra_env)
        
        print("\n✓ Build successful!")
        return True
        
    except subprocess.CalledProcessError as e:
        print(f"\n✗ Build failed with error code {e.returncode}")
        return False
    except FileNotFoundError:
        print(f"\n✗ ESP-IDF not found at {IDF_PATH}")
        print("  Set IDF_PATH environment variable to your ESP-IDF installation.")
        return False


def flash_firmware(port: str) -> bool:
    """Flash the firmware to the ESP32."""
    print(f"\nFlashing to {port}...")
    
    try:
        run_idf_command(["-p", port, "flash"])
        
        print("\n✓ Flash successful!")
        return True
        
    except subprocess.CalledProcessError as e:
        print(f"\n✗ Flash failed with error code {e.returncode}")
        return False


# ============================================================================
# Server Authentication & Registration
# ============================================================================

def authenticate() -> str | None:
    """Authenticate with the API and return access token."""
    import requests
    
    login_url = f"{API_BASE_URL}{AUTH_ENDPOINT}"
    
    print(f"\nAuthenticating with API: {login_url}")
    
    try:
        response = requests.post(
            login_url,
            json={"email": DEV_EMAIL, "password": DEV_PASSWORD},
            headers={"Content-Type": "application/json"},
            timeout=30
        )
        
        if response.status_code in (200, 201):
            data = response.json()
            token = data.get("accessToken") or data.get("accesToken")  # Handle typo in API
            if token:
                print(f"  ✓ Authentication successful token:{token}")
                return token
            else:
                print("  ✗ No access token in response")
                return None
        else:
            print(f"  ✗ Authentication failed: {response.status_code}")
            print(f"    Response: {response.text}")
            return None
            
    except requests.exceptions.RequestException as e:
        print(f"  ✗ Request failed: {e}")
        return None
    except ImportError:
        print("  ✗ requests not installed. Run: pip install requests")
        return None


def register_beacon(config: dict, token: str = None) -> str | None:
    """Register the beacon with the server and return the assigned ID."""
    import requests
    
    # Authenticate if no token provided
    if token is None:
        token = authenticate()
        if token is None:
            print("  ✗ Cannot register beacon without authentication")
            return None
    
    # Prepare server payload (exclude internal fields and id)
    payload = {k: v for k, v in config.items() if not k.startswith('_') and k != 'id'}

    pprint(payload)
    
    beacon_url = f"{API_BASE_URL}{BEACON_ENDPOINT}"
    
    print(f"\nRegistering beacon with server: {beacon_url}")
    print(f"  Serial: {config['serialNumber']}")
    
    try:
        response = requests.post(
            beacon_url,
            json=payload,
            headers={
                "Content-Type": "application/json",
                "Authorization": f"Bearer {token}"
            },
            timeout=30
        )
        
        if response.status_code in (200, 201):
            data = response.json()
            beacon_id = data.get("id")
            if beacon_id:
                print(f"  ✓ Beacon registered successfully! ID: {beacon_id}")
                return beacon_id
            else:
                print("  ✗ No ID in server response")
                return None
        else:
            print(f"  ✗ Server returned status {response.status_code}")
            print(f"    Response: {response.text}")
            return None
            
    except requests.exceptions.RequestException as e:
        print(f"  ✗ Request failed: {e}")
        return None
    except ImportError:
        print("  ✗ requests not installed. Run: pip install requests")
        return None

# ============================================================================
# Main
# ============================================================================

def main():
    parser = argparse.ArgumentParser(
        description="Provision a beacon with unique keys, build, flash, and register."
    )
    parser.add_argument(
        "--port", "-p",
        default=DEFAULT_PORT,
        help=f"Serial port for flashing (default: {DEFAULT_PORT})"
    )
    parser.add_argument(
        "--classroom", "-c",
        default=None,
        help="Classroom UUID to assign the beacon to"
    )
    parser.add_argument(
        "--serial", "-s",
        type=int,
        default=None,
        help="Serial number for the beacon (default: random)"
    )
    parser.add_argument(
        "--no-flash",
        action="store_true",
        help="Build only, don't flash"
    )
    parser.add_argument(
        "--no-clean",
        action="store_true",
        help="Don't clean before building"
    )
    parser.add_argument(
        "--no-register",
        action="store_true",
        help="Don't register with server"
    )
    parser.add_argument(
        "--output", "-o",
        default=None,
        help="Output path for config JSON (default: configs/beacon_<uuid>.json)"
    )
    
    args = parser.parse_args()
    
    print("=" * 60)
    print("       BEACON PROVISIONING TOOL")
    print("=" * 60)
    
    # Generate configuration
    print("\n[1/5] Generating beacon configuration...")
    config = generate_beacon_config(
        classroom_id=args.classroom,
        serial_number=args.serial
    )
    
    print(f"\nBeacon Configuration:")
    print(f"  Serial:      {config['serialNumber']}")
    print(f"  Classroom:   {config['classroom']}")
    print(f"  Version:     {config['programVersion']}")
    
    # Register with server first to get the ID
    beacon_id = None
    if not args.no_register:
        print("\n[2/5] Registering with server...")
        beacon_id = register_beacon(config)
        if beacon_id:
            config["id"] = beacon_id
        else:
            print("\n✗ Failed to register beacon with server")
            sys.exit(1)
    else:
        print("\n[2/5] Skipping registration (--no-register)")
        # Generate a local UUID if not registering
        config["id"] = str(uuid.uuid4())
        print(f"  Using local UUID: {config['id']}")
    
    # Save configuration
    configs_dir = PROJECT_DIR / "configs"
    configs_dir.mkdir(exist_ok=True)
    
    if args.output:
        output_path = Path(args.output)
    else:
        output_path = configs_dir / f"beacon_{config['id']}.json"
    
    save_config(config, output_path)
    
    # Build firmware
    print("\n[3/5] Building firmware...")
    if not build_firmware(config, clean=not args.no_clean):
        print("\n✗ Provisioning failed at build step")
        sys.exit(1)
    
    # Flash firmware
    if not args.no_flash:
        print("\n[4/5] Flashing firmware...")
        if not flash_firmware(args.port):
            print("\n✗ Provisioning failed at flash step")
            sys.exit(1)
        
    else:
        print("\n[4/5] Skipping flash (--no-flash)")
        print("[5/5] Skipping timestamp (--no-flash)")
    
    print("\n" + "=" * 60)
    print("       PROVISIONING COMPLETE")
    print("=" * 60)
    print(f"\nConfiguration saved to: {output_path}")
    print(f"Beacon UUID: {config['id']}")
    print("\nIMPORTANT: Keep the configuration file safe!")
    print("           It contains the secret keys for this beacon.")
    

if __name__ == "__main__":
    main()
