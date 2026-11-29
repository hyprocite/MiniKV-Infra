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

    //显示唤醒阻塞的epoll_wait 事件循环
    void wakeup();


private:

    // <--- 新增内部方法：消费 wakeup_fd_ 上的可读事件
    void handle_wakeup();
    // <--- 新增内部方法：在每轮 epoll_wait 结束后执行队列中的任务
    void do_pending_tasks();


    int epoll_fd_;         
    int wakeup_fd_;
    std::atomic<bool> running_;    //运行或终止的标志位
    std::unordered_map<int, EventCallback> callbacks_;  //回调fd
    std::vector<epoll_event> events_;   


    std::mutex pending_mutex_;            // <--- 新增：保护任务队列的锁
    std::vector<Task> pending_tasks_;     // <--- 新增：待执行的跨线程任务队列
};