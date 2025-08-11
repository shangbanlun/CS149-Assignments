#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>

std::mutex lock;

void boss(std::condition_variable& cv, bool& isQuit){
    std::this_thread::sleep_for(std::chrono::milliseconds(3000));

    // std::unique_lock<std::mutex> lk(lock);
    cv.notify_one();
    std::cout << "shit complete" << std::endl;

    std::this_thread::sleep_for(std::chrono::milliseconds(3000));
    cv.notify_one();
    std::cout << "shit complete" << std::endl;

    std::this_thread::sleep_for(std::chrono::milliseconds(3000));
    cv.notify_one();
    std::cout << "shit complete" << std::endl;

    isQuit = true;
}

void dog(std::condition_variable& cv, bool& isQuit){
    std::cout << "dog thread start!" << std::endl;
    std::unique_lock<std::mutex> lk(lock);
    while (true)
    {
        if (isQuit) return;
        cv.wait(lk);
        std::cout << "operation something" << std::endl;
    }
    
    // std::cout << "dog recive signal" << std::endl;
}

class My
{
private:
    /* data */
public:
    My(const char* t);
    const char* t;
    ~My();
    void print();
};

My::My(const char* t)
{
    this->t = t;
}

My::~My()
{
}

void My::print(){
    std::cout << this->t << std::endl;
}
int main(){
    // bool isQuit = false;
    // std::condition_variable cv;
    // std::thread t = std::thread(dog, std::ref(cv), std::ref(isQuit));
    // boss(cv, isQuit);
    // t.join();
    My my = My("t");
    my.print(); 
}