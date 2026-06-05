import asyncio
import subprocess
import websockets
import re
import os

# --- Configuration ---
# Get the directory where the script is located
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))

# Path to the compiled whisper command binary
# 1. Try looking in the same folder as the script
# 2. Try looking in the build folder relative to the script
# 3. Try looking in the build folder relative to the current working directory
POTENTIAL_PATHS = [
    os.path.join(SCRIPT_DIR, "command"),
    os.path.join(SCRIPT_DIR, "../../build/bin/whisper-command"),
    "./build/bin/whisper-command",
    "/workspace/build/bin/whisper-command"
]

BINARY_PATH = None
for path in POTENTIAL_PATHS:
    if os.path.exists(path):
        BINARY_PATH = path
        break

if BINARY_PATH is None:
    print("Warning: Could not automatically find whisper-command binary.")
    # Default fallback
    BINARY_PATH = "./command" 

# Arguments you would normally pass to the CLI
CMD_ARGS = [
    "-m", "models/ggml-base.en.bin",
    "-p", "Hello Whisper",
    # "-cmd", "commands.txt", # Uncomment if using guided mode
]

WS_HOST = "0.0.0.0"
WS_PORT = 9001

# Set of connected clients
connected_clients = set()

async def register(websocket):
    connected_clients.add(websocket)
    print(f"Client connected. Total clients: {len(connected_clients)}")
    try:
        await websocket.wait_closed()
    finally:
        connected_clients.remove(websocket)
        print(f"Client disconnected. Total clients: {len(connected_clients)}")

async def broadcast(message):
    if connected_clients:
        print(f"Broadcasting: {message}")
        # Create a list of tasks to send to all clients
        await asyncio.gather(*[client.send(message) for client in connected_clients], return_exceptions=True)

async def run_whisper():
    # Start the C++ binary using 'stdbuf' to force line-buffering.
    # -oL: stdout line buffered
    # -eL: stderr line buffered
    try:
        process = await asyncio.create_subprocess_exec(
            "stdbuf", "-oL", "-eL", BINARY_PATH,
            *CMD_ARGS,
            stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.STDOUT
        )
    except Exception as e:
        print(f"Error: Failed to start binary with stdbuf at {BINARY_PATH}: {e}")
        return

    print(f"Started whisper binary with stdbuf: {BINARY_PATH}")

    # Regex to capture the command from the output
    command_pattern = re.compile(r"Command '\s*(?:\x1b\[[0-9;]*m)?([^']+?)(?:\x1b\[[0-9;]*m)?'")

    try:
        while True:
            line_bytes = await process.stdout.readline()
            if not line_bytes:
                break
            
            line = line_bytes.decode('utf-8', errors='replace').strip()
            if not line:
                continue
            
            print(line)

            match = command_pattern.search(line)
            if match:
                detected_text = match.group(1)
                await broadcast(detected_text)
                
    except Exception as e:
        print(f"Error reading process: {e}")
    finally:
        try:
            process.terminate()
            await process.wait()
        except:
            pass

async def main():
    # Start the WebSocket server
    async with websockets.serve(register, WS_HOST, WS_PORT):
        print(f"WebSocket server started on ws://{WS_HOST}:{WS_PORT}")
        # Run the whisper process listener as a background task
        # so the event loop can continue handling WebSocket connections
        whisper_task = asyncio.create_task(run_whisper())
        
        # Keep the main function running until the whisper task finishes
        await whisper_task

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\nStopping wrapper...")
