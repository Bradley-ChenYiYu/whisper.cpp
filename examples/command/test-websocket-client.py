#!/usr/bin/env python3
"""
WebSocket test client for whisper.cpp voice command server.

Connects to the WebSocket server and displays received commands.

Usage:
    python3 examples/command/test-websocket-client.py --host 0.0.0.0 --port 9001
"""

import argparse
import json
import sys

try:
    import websocket
except ImportError:
    print("Error: websocket-client not installed")
    print("Install with: pip install websocket-client")
    sys.exit(1)


def on_message(ws, message):
    """Handle incoming WebSocket messages."""
    print(f"\n{'='*60}")
    print(f"RECEIVED: {message}")
    
    try:
        data = json.loads(message)
        print(f"{'='*60}")
        
        if data.get('type') == 'welcome':
            print(f"✓ Connected to whisper.cpp command server")
            print(f"  Clients connected: {data.get('clients', 'N/A')}")
            
        elif data.get('type') == 'command':
            print(f"✓ Voice Command Detected!")
            print(f"  Mode:        {data.get('mode', 'N/A')}")
            print(f"  Command:     {data.get('command', 'N/A')}")
            print(f"  Probability: {data.get('probability', 0)*100:.1f}%")
            print(f"  Duration:    {data.get('duration_ms', 0)} ms")
            print(f"  Timestamp:   {data.get('timestamp', 0)}")
            
        elif data.get('type') == 'telemetry':
            print(f"✓ Telemetry")
            print(f"  Active clients: {data.get('clients', 'N/A')}")
            
        else:
            print(f"? Unknown message type: {data.get('type', 'unknown')}")
            
    except json.JSONDecodeError:
        print(f"  (Not valid JSON)")
    
    print(f"{'='*60}\n")


def on_error(ws, error):
    """Handle WebSocket errors."""
    print(f"\nERROR: {error}\n")


def on_close(ws, close_status_code, close_msg):
    """Handle WebSocket connection close."""
    print(f"\nConnection closed (code={close_status_code}, msg={close_msg})\n")


def on_open(ws):
    """Handle WebSocket connection open."""
    print("Connected to WebSocket server!")
    print("Waiting for voice commands...")
    print("Say: 'Ok Whisper, start listening for commands.'")
    print("Then say your voice command.")
    print("-" * 60)
    
    # Send a ping to test the connection
    ws.send("ping")


def main():
    parser = argparse.ArgumentParser(description='WebSocket test client for whisper.cpp')
    parser.add_argument('--host', default='0.0.0.0', help='WebSocket server host (default: 0.0.0.0)')
    parser.add_argument('--port', type=int, default=9001, help='WebSocket server port (default: 9001)')
    parser.add_argument('--verbose', action='store_true', help='Enable verbose output')
    
    args = parser.parse_args()
    
    ws_url = f"ws://{args.host}:{args.port}"
    print(f"Connecting to {ws_url}...")
    
    ws = websocket.WebSocketApp(
        ws_url,
        on_open=on_open,
        on_message=on_message,
        on_error=on_error,
        on_close=on_close
    )
    
    # Run forever
    ws.run_forever()


if __name__ == '__main__':
    main()
