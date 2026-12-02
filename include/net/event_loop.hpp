#pragma once
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>
#include <sys/epoll.h>
#include <atomic>
#include <mutex>
class Eventloop
{
public:
    using EventCallback = std::function<void(int fd, uint32_t events)>;
    using Task = std::function<void()>;
    
    Eventloop();
    ~Eventloop();
    bool add_fd(int fd, uint32_t events, EventCallback cb);
    bool mod_fd(int fd, uint32_t events);
    bool del_fd(int fd);
    void run();
    void stop();

    //新增多线程投递任务接口 
    void queue_in_loop(Task task);

    //唤醒阻塞的epoll_wait 
    void wakeup();


private:

    
    void handle_wakeup();
   
    void do_pending_tasks();


    int epoll_fd_;         
    int wakeup_fd_;
    std::atomic<bool> running_;    //运行或终止的标志位
    std::unordered_map<int, EventCallback> callbacks_;  //回调fd
    std::vector<epoll_event> events_;   


    std::mutex pending_mutex_;           
    std::vector<Task> pending_tasks_;     
};