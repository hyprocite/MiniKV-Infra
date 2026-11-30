#pragma once
#include <functional>
#include <string>
#include <vector>
#include <map>
#include "http_codec.hpp"


struct HttpRequest {  //作为httpparser的快照保存
    std::string method;
    std::string path;   // 例如 "/kv/user_1" 或 "/health"
    std::string query;
    std::string body;
    bool keep_alive = true;
};


struct HttpResponse
{
    int status = 200;
    std::string reason = "OK";
    std::map<std::string, std::string> headers;
    std::string body;
    bool keep_alive = true;
};

struct Route
{
    using Handler = std::function<void(const HttpRequest&,HttpResponse&)>;
    std::string method,path;
    Handler handler;
    bool is_prefix = false;
};

struct  Router
{
    using Handler = std::function<void(const HttpRequest&,HttpResponse&)>;
    std::vector<Route> routes_;

    void get(std::string path , Handler h,bool is_prefix = false){add("GET",std::move(path),std::move(h),is_prefix);}
    void post(std::string path , Handler h,bool is_prefix = false){add("POST",std::move(path),std::move(h),is_prefix);}
    void del(std::string path , Handler h,bool  is_prefix = false){add("DELETE",std::move(path),std::move(h),is_prefix);}
    void put(std::string path , Handler h,bool is_prefix = false){add("PUT",std::move(path),std::move(h),is_prefix);}




    void add(std::string method , std::string path, Handler h, bool is_prefix = false )
    {
        routes_.push_back({std::move(method),std::move(path),std::move(h),is_prefix});   
    }

    bool dispatch(const HttpRequest& req , HttpResponse& resp)const{

        for(auto&  r : routes_)
        {
            if(r.method != req.method) continue;

            if(!r.is_prefix) //精确匹配分支
            {
                if(r.path == req.path) 
                {r.handler(req,resp); return true;}
            }
            else
            {
                if(req.path.size() >= r.path.size() && req.path.compare(0,r.path.size(),r.path) == 0) //前缀匹配命中
                {
                    r.handler(req,resp);
                    return true;
                }
            }
            

        }
        //找不到转入分支
        resp.status = 404;
        resp.reason = "Not Found";
        resp.headers["Content-Type"] = "text/plain";
        resp.body = "404 Not Found";
        return false;
    }





};


