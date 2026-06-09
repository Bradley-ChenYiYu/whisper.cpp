# Command with Websocket  

## Usage  

1. Build and run the docker for server:  

```bash
docker build -f .devops/main.Dockerfile -t whisper-cpp:websocket-test .
```

```bash
docker run --rm -it \
  --device /dev/snd \
  -e PULSE_SERVER=unix:${XDG_RUNTIME_DIR}/pulse/native \
  -v ${XDG_RUNTIME_DIR}/pulse/native:${XDG_RUNTIME_DIR}/pulse/native \
  -v ~/.config/pulse/cookie:/root/.config/pulse/cookie \
  --group-add $(getent group audio | cut -d: -f3) \
  --network host \
  --name whisper-run \
  whisper-cpp:websocket-test \
  bash
```

2. Start the server:  

```bash
./build/bin/whisper-command --ws-enable | ./build/bin/command-ws-server
```

3. Start client on whatever machine  

```python
import asyncio
import sys
import websockets

async def receive_only():
    uri = "ws://localhost:9001"
    
    print(f"Connecting to {uri}...")
    print("Listening for messages... Press Ctrl+C to stop.")
    
    try:
        async with websockets.connect(uri) as websocket:
            print("Connected! Waiting for data...\n")

            # Infinite loop to keep receiving
            while True:
                # This line waits until the server sends a message
                message = await websocket.recv()
                print(f"[Incoming]: {message}")

    except ConnectionRefusedError:
        print("\nError: Could not connect. Is the server running on port 9001?")
    except websockets.exceptions.ConnectionClosed:
        print("\nServer closed the connection.")
    except KeyboardInterrupt:
        print("\nDisconnecting...")

if __name__ == "__main__":
    try:
        asyncio.run(receive_only())
    except KeyboardInterrupt:
        print("\nClient stopped by user. Goodbye!")
        sys.exit(0)
```