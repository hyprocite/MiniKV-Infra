#pragma once
#include <memory>
#include <string>
#include <unordered_map>

#include "kv_handlers.hpp"
#include "../net/connection.hpp"
#include "../net/event_loop.hpp"
#include "ThreadPool.hpp"

inline std::string serialize_response(const HttpResponse& r) {
    std::string s;
    s.reserve(256 + r.body.size());
    s += "HTTP/1.1 " + std::to_string(r.status) + " " + r.reason + "\r\n";
    auto headers = r.headers;
    headers["Content-Length"] = std::to_string(r.body.size());
    if (!r.keep_alive) headers["Connection"] = "close";
    else               headers["Connection"] = "keep-alive";
    for (auto& [k, v] : headers) {
        s += k; s += ": "; s += v; s += "\r\n";
    }
    s += "\r\n";
    s += r.body;
    return s;
}


class minikv_server
{
    public:
        using CloseHook = std::function<void(const std::shared_ptr<Connection>&)>;
    void set_close_hook(CloseHook h) { close_hook_ = std::move(h); }

    explicit minikv_server(sharded_kv_store& store_, Eventloop& loop,ThreadPool& pool)
    :handlers_(store_) , loop_(loop),pool_(pool)
    {
        handlers_.register_routes(router_);
    }
    
    minikv_server(const minikv_server&) = delete;
    minikv_server& operator=(const minikv_server&) = delete;

    void on_new_connection(std::shared_ptr<Connection> c) {
        c->setMessageCallback([this](const std::shared_ptr<Connection>& conn) {
            on_bytes(conn);
        });
        c->setCloseCallback([this](const std::shared_ptr<Connection>& conn) {
            on_close(conn);
            if(close_hook_) close_hook_(conn);
            
        });
        if (!c->start()) c->close();
    }

    private:
        void on_bytes(const std::shared_ptr<Connection>& c)
        {
        auto& parser = parser_of(c);
            while (!c->input_buffer().empty()) {
                const size_t n = parser.push_chunk(c->input_buffer().const_span());
                c->input_buffer().consume(n);
                if (parser.has_error()) {
                    c->close();
                    return;
                }
                if (parser.request_finished()) {
                    std::weak_ptr<Connection> conn(c);
                    HttpRequest req{parser.method(),parser.url(),parser.query(),parser.body()};
                    parser.reset_state();
                    auto push_result = pool_.try_submit([conn,req,this]
                    {   

                        HttpResponse resp;
                        resp.keep_alive = req.keep_alive;
                        router_.dispatch(req,resp);
                        std::string serialized_resp = serialize_response(resp);
                        loop_.queue_in_loop([serialized_resp,conn]{
                            if(auto live_conn = conn.lock()) live_conn->send(serialized_resp);
                        });
                    });

                    
                    
              
                    if (c->closed() || !req.keep_alive) return;
                } 
                else if (n == 0 || c->input_buffer().empty()) 
                {
                    return;
                }
            }
        }

           void on_close(const std::shared_ptr<Connection>& c) {
        // 短轮询无状态；后续长轮询在此移除挂起请求
        parsers_.erase(c.get());
    }

    http_request_parser& parser_of(const std::shared_ptr<Connection>& c) {
        auto it = parsers_.find(c.get());
        if (it == parsers_.end())
            it = parsers_.emplace(c.get(), http_request_parser{}).first;
        return it->second;
    }

    private:
    CloseHook close_hook_;
    ThreadPool& pool_;
    KvHandlers handlers_;
    Router router_;
    Eventloop& loop_;
    std::unordered_map<const Connection*, http_request_parser> parsers_;
};