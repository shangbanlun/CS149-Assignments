#include <thread>
#include <mutex>
#include <functional>
#include "tasksys.h"
#include <iostream>


IRunnable::~IRunnable() {}

ITaskSystem::ITaskSystem(int num_threads) {}
ITaskSystem::~ITaskSystem() {}

/*
 * ================================================================
 * Serial task system implementation
 * ================================================================
 */

const char* TaskSystemSerial::name() {
    return "Serial";
}

TaskSystemSerial::TaskSystemSerial(int num_threads): ITaskSystem(num_threads) {
}

TaskSystemSerial::~TaskSystemSerial() {}

void TaskSystemSerial::run(IRunnable* runnable, int num_total_tasks) {
    for (int i = 0; i < num_total_tasks; i++) {
        runnable->runTask(i, num_total_tasks);
    }
}

TaskID TaskSystemSerial::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                          const std::vector<TaskID>& deps) {
    // You do not need to implement this method.
    return 0;
}

void TaskSystemSerial::sync() {
    // You do not need to implement this method.
    return;
}

/*
 * ================================================================
 * Parallel Task System Implementation
 * ================================================================
 */

const char* TaskSystemParallelSpawn::name() {
    return "Parallel + Always Spawn";
}

TaskSystemParallelSpawn::TaskSystemParallelSpawn(int num_threads): ITaskSystem(num_threads) {
    //
    // TODO: CS149 student implementations may decide to perform setup
    // operations (such as thread pool construction) here.
    // Implementations are free to add new class member variables
    // (requiring changes to tasksys.h).
    //
    this->num_threads = num_threads;
}

TaskSystemParallelSpawn::~TaskSystemParallelSpawn() {}

void workerStart(IRunnable* runnable, int* taskID, const int &num_total_tasks, std::mutex* taskIDLock){
    while (true)
    {
        int i;
        taskIDLock->lock();
        i = ++(*taskID);
        taskIDLock->unlock();
        
        if (i >= num_total_tasks) break;
        runnable->runTask(i, num_total_tasks);
    }
}

void TaskSystemParallelSpawn::run(IRunnable* runnable, int num_total_tasks) {
    //
    // TODO: CS149 students will modify the implementation of this
    // method in Part A.  The implementation provided below runs all
    // tasks sequentially on the calling thread.
    //
    
    std::thread workers[this->num_threads];
    int taskID = -1;
    std::mutex taskIDLock;

    for (int i = 1; i < this->num_threads; i++) {
        workers[i] = std::thread(workerStart, runnable, &taskID, num_total_tasks, &taskIDLock);
    }
    workerStart(runnable, &taskID, num_total_tasks, &taskIDLock);

    for (int i = 1; i < this->num_threads; i++) {
        workers[i].join();
    }
    
}

TaskID TaskSystemParallelSpawn::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                 const std::vector<TaskID>& deps) {
    // You do not need to implement this method.
    return 0;
}

void TaskSystemParallelSpawn::sync() {
    // You do not need to implement this method.
    return;
}

/*
 * ================================================================
 * Parallel Thread Pool Spinning Task System Implementation
 * ================================================================
 */

const char* TaskSystemParallelThreadPoolSpinning::name() {
    return "Parallel + Thread Pool + Spin";
}

void threadPoolSpinningWorkerStart(ThreadState* threadState){
    while (true)
    {
        threadState->lock.lock();
        threadState->numWaitingThreads += 1;
        threadState->lock.unlock();
        while (true) {
            if (threadState->num_total_tasks != -1) break;
        }
        while (true) {
            if (threadState->done) break;
        }            
        threadState->lock.lock();
        threadState->numWaitingThreads -= 1;
        threadState->lock.unlock();

        int i;
        while (true)
        {
            threadState->lock.lock();
            i = (threadState->taskID)++;
            threadState->lock.unlock();
            
            if (i >= threadState->num_total_tasks) break;
            threadState->runnable->runTask(i, threadState->num_total_tasks);
        }
    }
    
}

TaskSystemParallelThreadPoolSpinning::TaskSystemParallelThreadPoolSpinning(int num_threads): ITaskSystem(num_threads) {
    //
    // TODO: CS149 student implementations may decide to perform setup
    // operations (such as thread pool construction) here.
    // Implementations are free to add new class member variables
    // (requiring changes to tasksys.h).
    //

    this->num_threads = num_threads;
    this->workers = new std::thread[num_threads];
    this->threadState = new ThreadState();
    this->threadState->numWaitingThreads = 0;
    this->threadState->done = false;

    for (int i = 1; i < this->num_threads; i++) {
        this->workers[i] = std::thread(threadPoolSpinningWorkerStart, this->threadState);
    }
}

TaskSystemParallelThreadPoolSpinning::~TaskSystemParallelThreadPoolSpinning() {
    this->threadState->done = true;
    this->threadState->num_total_tasks = 0;
    for (int i = 1; i < this->num_threads; i++) {
        this->workers[i].join();
    }
    
    delete[] this->workers;
    delete this->threadState;
}

void TaskSystemParallelThreadPoolSpinning::run(IRunnable* runnable, int num_total_tasks) {
    //
    // TODO: CS149 students will modify the implementation of this
    // method in Part A.  The implementation provided below runs all
    // tasks sequentially on the calling thread.
    //

    this->threadState->taskID = 0;
    this->threadState->num_total_tasks = num_total_tasks;
    this->threadState->runnable = runnable;

    int i;
    while (true)
    {
        this->threadState->lock.lock();
        i = (threadState->taskID)++;
        this->threadState->lock.unlock();
        
        if (i >= threadState->num_total_tasks) break;
        threadState->runnable->runTask(i, threadState->num_total_tasks);
    }


    while (true){
        if (this->threadState->numWaitingThreads == this->num_threads - 1) {
            return;
        }
    }
}

TaskID TaskSystemParallelThreadPoolSpinning::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                              const std::vector<TaskID>& deps) {
    // You do not need to implement this method.
    return 0;
}

void TaskSystemParallelThreadPoolSpinning::sync() {
    // You do not need to implement this method.
    return;
}

/*
 * ================================================================
 * Parallel Thread Pool Sleeping Task System Implementation
 * ================================================================
 */

const char* TaskSystemParallelThreadPoolSleeping::name() {
    return "Parallel + Thread Pool + Sleep";
}

void threadPoolSleepingWorkerStart(ThreadState* threadState){
    while (true)
    {
        std::unique_lock<std::mutex> lk(threadState->lock);
        threadState->numWaitingThreads += 1;
        threadState->cv.wait(lk);
        if (threadState->done) return;
        threadState->numWaitingThreads -= 1;
        int i;
        while (true)
        {
            i = (threadState->taskID)++;
            lk.unlock();
            
            if (i >= threadState->num_total_tasks) break;
            threadState->runnable->runTask(i, threadState->num_total_tasks);

            lk.lock();
        }
    }
}

TaskSystemParallelThreadPoolSleeping::TaskSystemParallelThreadPoolSleeping(int num_threads): ITaskSystem(num_threads) {
    //
    // TODO: CS149 student implementations may decide to perform setup
    // operations (such as thread pool construction) here.
    // Implementations are free to add new class member variables
    // (requiring changes to tasksys.h).
    //

    this->num_threads = num_threads;
    this->workers = new std::thread[num_threads];
    this->threadState = new ThreadState();
    this->threadState->numWaitingThreads = 0;
    this->threadState->done = false;

    for (int i = 1; i < this->num_threads; i++) {
        this->workers[i] = std::thread(threadPoolSleepingWorkerStart, this->threadState);
    }
}

TaskSystemParallelThreadPoolSleeping::~TaskSystemParallelThreadPoolSleeping() {
    //
    // TODO: CS149 student implementations may decide to perform cleanup
    // operations (such as thread pool shutdown construction) here.
    // Implementations are free to add new class member variables
    // (requiring changes to tasksys.h).
    //

    this->threadState->done = true;
    this->threadState->cv.notify_all();
    for (int i = 1; i < this->num_threads; i++) {
        this->workers[i].join();
    }
    
    delete[] this->workers;
    delete this->threadState;
}

void TaskSystemParallelThreadPoolSleeping::run(IRunnable* runnable, int num_total_tasks) {


    //
    // TODO: CS149 students will modify the implementation of this
    // method in Parts A and B.  The implementation provided below runs all
    // tasks sequentially on the calling thread.
    //

    this->threadState->taskID = 0;
    this->threadState->num_total_tasks = num_total_tasks;
    this->threadState->runnable = runnable;

    this->threadState->cv.notify_all();
    // * work section for main thread
    std::unique_lock<std::mutex> lk(threadState->lock);
    int i;
    while (true)
    {
        i = (threadState->taskID)++;
        lk.unlock();
        
        if (i >= threadState->num_total_tasks) break;
        threadState->runnable->runTask(i, threadState->num_total_tasks);

        lk.lock();
    }

    while (true){
        if (this->threadState->numWaitingThreads == this->num_threads - 1) {
            return;
        }
    }
}

TaskID TaskSystemParallelThreadPoolSleeping::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                    const std::vector<TaskID>& deps) {


    //
    // TODO: CS149 students will implement this method in Part B.
    //

    return 0;
}

void TaskSystemParallelThreadPoolSleeping::sync() {

    //
    // TODO: CS149 students will modify the implementation of this method in Part B.
    //

    return;
}
