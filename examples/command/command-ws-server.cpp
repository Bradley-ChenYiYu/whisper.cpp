// WebSocket server for publishing detected commands
//
// This server receives commands from the voice command processor via stdin
// and broadcasts them to all connected WebSocket clients.
//
// Protocol: Line-delimited JSON on stdin
// Format: {"type": "command", "mode": "...", "command": "...", "probability": 0.95, "timestamp": ..., "duration_ms": ...}
//

#define ASIO_STANDALONE

#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>

#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <chrono>
#include <atomic>
#include <sstream>
#include <iomanip>

// WebSocket++ types
typedef websocketpp::server<websocketpp::config::asio> server;
typedef websocketpp::connection_hdl connection_hdl;
typedef server::message_ptr message_ptr;
typedef websocketpp::connection<websocketpp::config::asio> connection_type;
typedef std::shared_ptr<connection_type> connection_ptr;

struct CommandMessage {
    std::string type;
    std::string mode;
    std::string command;
    double probability;
    int64_t timestamp;
    int64_t duration_ms;
};

class WebSocketServer {
public:
    WebSocketServer(const std::string& host, int port, bool verbose)
        : m_host(host), m_port(port), m_verbose(verbose), m_running(false) {}

    ~WebSocketServer() {
        stop();
    }

    bool start() {
        try {
            // Clear logging or set to minimal
            m_endpoint.clear_access_channels(websocketpp::log::alevel::all);
            m_endpoint.clear_error_channels(websocketpp::log::elevel::all);

            if (m_verbose) {
                m_endpoint.set_access_channels(websocketpp::log::alevel::connect | 
                                              websocketpp::log::alevel::disconnect);
                m_endpoint.set_error_channels(websocketpp::log::elevel::all);
            }

            // Initialize Asio transport
            m_endpoint.init_asio();

            // Set up handlers
            m_endpoint.set_open_handler([this](connection_hdl hdl) {
                on_open(hdl);
            });

            m_endpoint.set_close_handler([this](connection_hdl hdl) {
                on_close(hdl);
            });

            m_endpoint.set_message_handler([this](connection_hdl hdl, message_ptr msg) {
                on_message(hdl, msg);
            });

            // Start listening
            m_endpoint.listen(m_port);

            // Start accepting connections
            m_endpoint.start_accept();

            m_running = true;

            std::cout << "WebSocket server started on ws://" << m_host << ":" << m_port << std::endl;
            std::cout << "Waiting for connections..." << std::endl;

            // Start reading from stdin in a separate thread
            m_stdin_thread = std::thread(&WebSocketServer::read_stdin, this);

            // Run the event loop (blocks until stop is called)
            m_endpoint.run();

            return true;
        } catch (const std::exception& e) {
            std::cerr << "Failed to start WebSocket server: " << e.what() << std::endl;
            return false;
        }
    }

    void stop() {
        if (m_running) {
            m_running = false;
            m_endpoint.stop_listening();
            m_endpoint.stop();

            if (m_stdin_thread.joinable()) {
                m_stdin_thread.join();
            }

            std::cout << "WebSocket server stopped" << std::endl;
        }
    }

    void broadcast(const std::string& message) {
        std::lock_guard<std::mutex> lock(m_connections_mutex);

        // Create a snapshot of connections to avoid holding lock during send
        std::vector<connection_hdl> connections = m_connections;

        for (const auto& hdl : connections) {
            try {
                m_endpoint.send(hdl, message, websocketpp::frame::opcode::text);
                if (m_verbose) {
                    connection_ptr conn = std::static_pointer_cast<connection_type>(hdl.lock());
                    std::cout << "[BROADCAST] Sent to connection: " << conn->get_remote_endpoint() << std::endl;
                }
            } catch (const std::exception& e) {
                if (m_verbose) {
                    std::cerr << "[ERROR] Failed to send message: " << e.what() << std::endl;
                }
            }
        }
    }

private:
    void on_open(connection_hdl hdl) {
        std::lock_guard<std::mutex> lock(m_connections_mutex);
        m_connections.push_back(hdl);

        connection_ptr conn = std::static_pointer_cast<connection_type>(hdl.lock());
        std::cout << "[CONNECT] Client connected: " << conn->get_remote_endpoint() 
                  << " (Total: " << m_connections.size() << ")" << std::endl;

        // Send welcome message
        std::stringstream ss;
        ss << "{\"type\":\"welcome\",\"message\":\"Connected to whisper.cpp command server\",\"clients\":" 
           << m_connections.size() << "}";
        m_endpoint.send(hdl, ss.str(), websocketpp::frame::opcode::text);
    }

    void on_close(connection_hdl hdl) {
        std::lock_guard<std::mutex> lock(m_connections_mutex);

        // Remove from connections list - use lambda since weak_ptr doesn't support ==
        m_connections.erase(
            std::remove_if(m_connections.begin(), m_connections.end(),
                [&hdl](const connection_hdl& conn) {
                    return conn.lock() == hdl.lock();
                }),
            m_connections.end()
        );

        connection_ptr conn = std::static_pointer_cast<connection_type>(hdl.lock());
        std::cout << "[DISCONNECT] Client disconnected: " << conn->get_remote_endpoint() 
                  << " (Total: " << m_connections.size() << ")" << std::endl;
    }

    void on_message(connection_hdl hdl, message_ptr msg) {
        std::string received = msg->get_payload();
        connection_ptr conn = std::static_pointer_cast<connection_type>(hdl.lock());

        if (m_verbose) {
            std::cout << "[RECEIVED] From " << conn->get_remote_endpoint() << ": " << received << std::endl;
        }

        // Echo back for testing
        m_endpoint.send(hdl, received, websocketpp::frame::opcode::text);

        // Handle simple commands
        if (received == "ping") {
            m_endpoint.send(hdl, "pong", websocketpp::frame::opcode::text);
        } else if (received == "telemetry") {
            std::lock_guard<std::mutex> lock(m_connections_mutex);
            std::stringstream ss;
            ss << "{\"type\":\"telemetry\",\"clients\":" << m_connections.size() << "}";
            m_endpoint.send(hdl, ss.str(), websocketpp::frame::opcode::text);
        }
    }

    void read_stdin() {
        std::string line;

        while (m_running && std::getline(std::cin, line)) {
            // Skip empty lines
            if (line.empty()) {
                continue;
            }

            // Trim whitespace
            size_t start = line.find_first_not_of(" \t\n\r");
            size_t end = line.find_last_not_of(" \t\n\r");
            if (start != std::string::npos && end != std::string::npos) {
                line = line.substr(start, end - start + 1);
            } else {
                continue;
            }

            if (line.empty()) {
                continue;
            }

            // Validate it looks like JSON
            if (line[0] != '{') {
                if (m_verbose) {
                    std::cerr << "[WARN] Invalid message format (not JSON): " << line << std::endl;
                }
                continue;
            }

            if (m_verbose) {
                std::cout << "[RECEIVED FROM STDIN] " << line << std::endl;
            }

            // Broadcast to all WebSocket clients
            broadcast(line);
        }

        if (!m_running) {
            std::cout << "[STDIN] stdin thread shutting down" << std::endl;
        } else if (std::cin.eof()) {
            std::cout << "[STDIN] EOF reached" << std::endl;
        } else {
            std::cerr << "[STDIN] Error reading from stdin" << std::endl;
        }
    }

    server m_endpoint;
    std::string m_host;
    int m_port;
    bool m_verbose;
    std::atomic<bool> m_running;
    std::vector<connection_hdl> m_connections;
    std::mutex m_connections_mutex;
    std::thread m_stdin_thread;
};

void print_usage(const char* program_name) {
    std::cout << "\n";
    std::cout << "Usage: " << program_name << " [options]\n";
    std::cout << "\n";
    std::cout << "WebSocket server for whisper.cpp command processor\n";
    std::cout << "\n";
    std::cout << "Options:\n";
    std::cout << "  --ws-host HOST    Bind to HOST (default: 0.0.0.0)\n";
    std::cout << "  --ws-port PORT    Listen on PORT (default: 9001)\n";
    std::cout << "  --verbose         Enable verbose logging\n";
    std::cout << "  --help            Show this help message\n";
    std::cout << "\n";
    std::cout << "Example:\n";
    std::cout << "  " << program_name << " --ws-port 9001 --verbose\n";
    std::cout << "\n";
    std::cout << "Protocol:\n";
    std::cout << "  Receives line-delimited JSON from stdin and broadcasts to all WebSocket clients.\n";
    std::cout << "  JSON format: {\"type\":\"command\",\"mode\":\"...\",\"command\":\"...\",\"probability\":0.95,\"timestamp\":1234567890,\"duration_ms\":450}\n";
    std::cout << "\n";
}

int main(int argc, char* argv[]) {
    std::string host = "0.0.0.0";
    int port = 9001;
    bool verbose = false;

    // Parse command-line arguments
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            print_usage(argv[0]);
            return 0;
        }
        else if (arg == "--ws-host") {
            if (i + 1 < argc) {
                host = argv[++i];
            } else {
                std::cerr << "Error: --ws-host requires an argument\n";
                return 1;
            }
        }
        else if (arg == "--ws-port") {
            if (i + 1 < argc) {
                port = std::stoi(argv[++i]);
            } else {
                std::cerr << "Error: --ws-port requires an argument\n";
                return 1;
            }
        }
        else if (arg == "--verbose") {
            verbose = true;
        }
        else {
            std::cerr << "Error: Unknown argument: " << arg << "\n";
            print_usage(argv[0]);
            return 1;
        }
    }

    std::cout << "========================================\n";
    std::cout << "whisper.cpp WebSocket Command Server\n";
    std::cout << "========================================\n";
    std::cout << "Host: " << host << "\n";
    std::cout << "Port: " << port << "\n";
    std::cout << "Verbose: " << (verbose ? "yes" : "no") << "\n";
    std::cout << "========================================\n";

    WebSocketServer server(host, port, verbose);

    if (!server.start()) {
        std::cerr << "Failed to start WebSocket server\n";
        return 1;
    }

    return 0;
}
