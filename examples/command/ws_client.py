import asyncio
import websockets

# --- Configuration ---
# Use "localhost" if running on the same machine as the server
# Use the container name (e.g., "whisper") if running in another container on the same network
WS_URL = "ws://localhost:9001"

async def listen_for_commands():
    print(f"Connecting to whisper server at {WS_URL}...")
    try:
        async with websockets.connect(WS_URL) as websocket:
            print("Connected! Waiting for voice commands...")
            print("Press Ctrl+C to stop.")
            
            while True:
                try:
                    # Wait for a message from the server
                    message = await websocket.recv()
                    print(f"🎤 Detected Command: {message}")
                except websockets.ConnectionClosed:
                    print("Connection closed by the server.")
                    break
    except Exception as e:
        print(f"Could not connect to server: {e}")

if __name__ == "__main__":
    try:
        asyncio.run(listen_for_commands())
    except KeyboardInterrupt:
        print("\nClient stopped.")
