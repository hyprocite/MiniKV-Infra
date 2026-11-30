#pragma once
#include <string>
#include <atomic>
#include <cstdint>
#include "../net/Router.hpp"
#include "sharded_kv_store.hpp"


class KvHandlers
{
public:
     explicit KvHandlers(sharded_kv_store& store) : store_(store) {}
    
     void register_routes(Router& router)
     {
        //两个精确匹配  is_prefix 为false默认
        router.get("/health", [this](const HttpRequest& req, HttpResponse& resp) {
            handle_health(req, resp);
        });
        router.get("/stats", [this](const HttpRequest& req, HttpResponse& resp) {
            handle_stats(req, resp);
        });


        router.get("/kv/", 
            [this](const HttpRequest& req, HttpResponse& resp) {
            handle_get(req, resp);},true);
        router.put("/kv/", 
            [this](const HttpRequest& req, HttpResponse& resp) {
            handle_put(req, resp);},true);
        router.del("/kv/", 
            [this](const HttpRequest& req, HttpResponse& resp) {
            handle_del(req, resp);},true);
     }

private:

     static std::string extract_key(const std::string& path)
     {  
        constexpr std::size_t prefix_len = 4;
        if(path.size() <= prefix_len)//空判断
        {
            return "";
        }
        return path.substr(prefix_len);
     }

     void handle_get(const HttpRequest& req, HttpResponse& resp)
     {
        std::string key = extract_key(req.path);
        if(key.empty())
        {
            resp.status = 400;
            resp.reason = "Bad Request";
            resp.body = "Empty key\n";
            return;
        }
        get_count_.fetch_add(1,std::memory_order_relaxed);
        auto value = store_.get(key);
        if(!value.has_value())
        {
            miss_count_.fetch_add(1, std::memory_order_relaxed);
            resp.status = 404;
            resp.reason = "Not Found";
            resp.body = "Key not found\n";
            return;
        }
        hit_count_.fetch_add(1, std::memory_order_relaxed);
        resp.status = 200;
        resp.reason = "OK";
        resp.body = *value;
     }

    void handle_del(const HttpRequest& req, HttpResponse& resp)
     {
        std::string key = extract_key(req.path);
        if(key.empty())
        {
            resp.status = 400;
            resp.reason = "Bad Request";
            resp.body = "Empty key\n";
            return;
        }
        del_count_.fetch_add(1, std::memory_order_relaxed);
        if(!store_.del(key))
        {
            resp.status = 404;
            resp.reason = "Not Found";
            resp.body = "Key not found\n";
            return;
        }
            resp.status = 200;
            resp.reason = "OK";
            resp.body = "Deleted\n";
     }
    void handle_put(const HttpRequest& req, HttpResponse& resp)
     {
        std::string key = extract_key(req.path);
        if(key.empty())
        {
            resp.status = 400;
            resp.reason = "Bad Request";
            resp.body = "Empty key\n";
            return;
        }
        put_count_.fetch_add(1,std::memory_order_relaxed);
        store_.set(key,req.body);
        resp.status = 200;
        resp.reason = "OK";
        resp.body = "OK\n";

     }
    void handle_health(const HttpRequest&, HttpResponse& resp)
     {
        resp.status = 200;
        resp.reason = "OK";
        resp.body = "OK\n";
     }
    void handle_stats(const HttpRequest&, HttpResponse& resp)
     {
        resp.status = 200;
        resp.headers["Content-Type"] = "application/json";
        std::string stats = "store size:" + std::to_string(store_.size())
                          + "\nget count:" + std::to_string(get_count_.load())
                          +"\nhit count:"  + std::to_string(hit_count_.load())
                          + "\n miss count:" + std::to_string(miss_count_.load())
                          + "\nput count:" + std::to_string(put_count_.load())
                          + "\ndel count:" + std::to_string(del_count_.load()) + "\n";
        resp.reason = "OK";
        resp.body = stats;
                        }

private:
    sharded_kv_store& store_;
    std::atomic<std::uint64_t> get_count_{0};
    std::atomic<std::uint64_t> hit_count_{0};
    std::atomic<std::uint64_t> miss_count_{0};
    std::atomic<std::uint64_t> put_count_{0};
    std::atomic<std::uint64_t> del_count_{0};


};