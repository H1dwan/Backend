#include <boost/asio.hpp>
#include <iostream>
#include <thread>
#include <vector>
#include <memory>

using namespace boost::asio;
using namespace boost::system;
using ip::tcp;

constexpr unsigned short PORT = 9000;
constexpr size_t MAX_BUFFER_SIZE = 65535;

class Session : public std::enable_shared_from_this<Session> {
public:
    Session(tcp::socket socket) : socket_(std::move(socket)) {}

    void start() {
        readHeader();
    }

private:
    void readHeader() {
        auto self(shared_from_this());
        async_read(socket_, buffer(header_, 2),
            [this, self](error_code ec, size_t /*length*/) {
                if (!ec) {
                    // 解析body长度（大端字节序）
                    uint16_t body_length = (header_[0] << 8) | header_[1];
                    readBody(body_length);
                }
                else {
                    handleError(ec);
                }
            });
    }

    void readBody(uint16_t length) {
        auto self(shared_from_this());
        body_.resize(length);

        async_read(socket_, buffer(body_.data(), length),
            [this, self](error_code ec, size_t /*length*/) {
                if (!ec) {
                    processRequest();
                    writeResponse();
                }
                else {
                    handleError(ec);
                }
            });
    }

    void processRequest() {
        // 示例处理逻辑：原样返回请求数据
        response_header_[0] = header_[0];
        response_header_[1] = header_[1];
        response_body_ = body_;

        // 可以在此处添加业务逻辑处理
        // 例如：std::string response = process(body_.data());
    }

    void writeResponse() {
        auto self(shared_from_this());
        std::vector<const_buffer> buffers;
        buffers.push_back(buffer(response_header_, 2));
        buffers.push_back(buffer(response_body_));

        async_write(socket_, buffers,
            [this, self](error_code ec, size_t /*length*/) {
                if (!ec) {
                    // 继续处理下一个请求
                    readHeader();
                }
                else {
                    handleError(ec);
                }
            });
    }

    void handleError(error_code ec) {
        if (ec != error::operation_aborted) {
            // 记录错误日志
            std::cerr << "Error: " << ec.message() << std::endl;
        }
    }

    tcp::socket socket_;
    char header_[2];
    std::vector<char> body_;
    char response_header_[2];
    std::vector<char> response_body_;
};

class Server {
public:
    Server(io_context& io, unsigned short port)
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)) {
        accept();
    }

private:
    void accept() {
        acceptor_.async_accept(
            [this](error_code ec, tcp::socket socket) {
                if (!ec) {
                    std::cout << "Client connected: " << socket.remote_endpoint() << std::endl;
                    std::make_shared<Session>(std::move(socket))->start();
                }
                else {
                    std::cerr << "Accept error: " << ec.message() << std::endl;
                }
                accept();
            });
    }

    tcp::acceptor acceptor_;
};

int main() {
    try {
        io_context io;
        Server server(io, PORT);

        // 启动IO线程池（建议线程数 = CPU核心数 × 2）
        size_t thread_pool_size = 4;

        std::vector<std::thread> threads;
        for (size_t i = 0; i < thread_pool_size; ++i) {
            threads.emplace_back([&io] { io.run(); });
        }

        std::cout << "Server started on port " << PORT << std::endl;

        for (auto& t : threads) {
            if (t.joinable()) t.join();
        }
    }
    catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }
    return 0;
}
