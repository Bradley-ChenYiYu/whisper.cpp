# Command with Websocket  

## Usage  

1. Build and run the docker for server:  

CPU inference image:  

```bash
docker build -f .devops/main.Dockerfile -t whisper-cpp:websocket .
```

NVIDIA GPU inference image:  

```bash
docker build -f .devops/main-cuda.Dockerfile -t whisper-cpp:websocket-cuda .
```

Start the container:  

```bash
AUDIO_GID=$(getent group audio | cut -d: -f3) \
  docker compose -f scripts/whisper.cpp/examples/command/compose.yml run --build --rm whisper bash
```

or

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

2. Start the server:  

```bash
./build/bin/whisper-command --ws-enable | ./build/bin/command-ws-server
```

With defined commands:
```bash
./build/bin/whisper-command --ws-enable -cmd examples/command/commands.txt | ./build/bin/command-ws-server
```

3. Start client on whatever machine  

Example py script: [test-websocket-client.py](test-websocket-client.py)  
