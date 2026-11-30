#include "../include/net/event_loop.hpp"

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <unistd.h>
#include <iostream>
#include <sys/eventfd.h>

Eventloop::Eventloop():epoll_fd_(-1), running_(false),events_(64) ,wakeup_fd_(-1)//构造函数, epoll create
{
    epoll_fd_ = ::epoll_create1(0);   
    if (epoll_fd_ == -1) {
        throw std::runtime_error(std::string("epoll_create1 failed: ") + std::strerror(errno));
        }
    wakeup_fd_ = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if(wakeup_fd_ < 0)
    {
        close(epoll_fd_);
        epoll_fd_ = -1;
        throw std::runtime_error(std::string("eventfd failed:: ") + std::strerror(errno));
    
    }

    this->add_fd(wakeup_fd_, EPOLLIN,[this](int, uint32_t){this->handle_wakeup();} );
    
}


Eventloop::~Eventloop()
{  
    if(epoll_fd_ != -1){
    close(epoll_fd_);
    epoll_fd_ = -1;
    }
    if (wakeup_fd_ != -1) ::close(wakeup_fd_);
}

bool Eventloop::add_fd(int fd, uint32_t events, EventCallback cb)
{
    //逻辑， 先检查fd是否使用过， 防止回调被覆盖
    if (callbacks_.count(fd)) {
        std::cerr << "EventLoop::add_fd: fd " << fd
                  << " already registered\n";
        return false;
    }

    epoll_event ev{};        //在这里创建ev 而后添加
    ev.events = events;
    ev.data.fd = fd;

    if (::epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, fd, &ev) == -1) {   //epoll_ctl
        std::cerr << "epoll_ctl ADD fd=" << fd
                  << " failed: " << std::strerror(errno) << "\n";
        return false;
    }

    callbacks_[fd] = std::move(cb);
    return true;
}

bool Eventloop :: mod_fd(int fd, uint32_t events )
{
    if (!callbacks_.count(fd))  //若没使用过则报错
    {
        std::cerr << "EventLoop::mod_fd: fd " << fd
                  << " not registered\n";
        return false;
    }

        epoll_event ev{};
        ev.events = events;
        ev.data.fd = fd;

        if (::epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev) == -1)
         {
        std::cerr << "epoll_ctl MOD fd=" << fd
                  << " failed: " << std::strerror(errno) << "\n";
        return false;
        }


    return true;
    
}

bool Eventloop :: del_fd(int fd)
{
    if(!callbacks_.count(fd))
    {
        std::cerr << "EventLoop::del_fd: fd " << fd
                  << " not registered\n";
        return false;
    }
    if(::epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr) == -1)
    {
        std::cerr << "EventLoop::del_fd: fd " << fd
                  << " failed to delete\n";
        return false;
    }
    callbacks_.erase(fd);
    return true;
}

//多线程任务投递

void Eventloop :: queue_in_loop(Task task)
{
    if(!task) return;
    {
        std::lock_guard<std::mutex> lock(pending_mutex_);
        pending_tasks_.push_back(std::move(task));
    }//释放锁后采取唤醒
    wakeup();
}

void Eventloop :: wakeup() //主动epoll唤醒 写入最小八字节
{
    uint64_t one = 1;
    ssize_t n = ::write(wakeup_fd_, &one, sizeof(one));
    if(n != sizeof(one) && errno != EAGAIN)
    {
        std::cerr << "wakeup failed:" << std::strerror(errno) << "\n";
    }
}

void Eventloop :: handle_wakeup()
{
     uint64_t one = 0;
     ::read(wakeup_fd_, &one, sizeof(one));
}

void Eventloop :: do_pending_tasks()
{
    std::vector<Task> tasks;
    {
        std::lock_guard<std::mutex> lock(pending_mutex_);
        tasks.swap(pending_tasks_);
    }   
    for (auto& task : tasks) 
    {
    task(); 
    }
}


void Eventloop :: run()
{
    running_ = true;
    while(running_)
    {
     int n = epoll_wait(epoll_fd_,events_.data(), static_cast<int>(events_.size()), -1);  //阻塞等待事件发生

        if(n < 0)
        {
            if(errno == EINTR)
            {
                continue;
            }
            std::cerr << "epoll_wait failed:"<< std::strerror(errno) << "\n";

         
        }
        else
        {
            for(int i = 0 ; i < n;i++)   //整体逻辑，有事件，取出，执行
            {
                int fd = events_[i].data.fd;
                uint32_t ev = events_[i].events;
                EventCallback cb;
                auto it = callbacks_.find(fd); //取出键值对cb
                if(it != callbacks_.end())
                {
                    cb = it-> second; // 若不是
                }
                if(cb)
                {
                    cb(fd,ev);
                }
            }
        }
        do_pending_tasks();
    }
}



void Eventloop :: stop()   //注 若这里的事件循环在epoll_wait 中阻塞 stop则不会唤醒它
{
    running_ = false;
    wakeup();
}