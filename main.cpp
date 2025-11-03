// tiny_engine.cpp - illustrative only (C++17+)
#include <vector>
#include <thread>
#include <atomic>
#include <functional>
#include <queue>
#include <mutex>
#include <condition_variable>

// ----- Job system (very small) -----
class ThreadPool {
    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;
    std::mutex qmut;
    std::condition_variable cv;
    std::atomic<bool> stop{false};

public:
    ThreadPool(size_t n) {
        for(size_t i=0;i<n;++i) workers.emplace_back([this]{ this->worker_loop(); });
    }
    ~ThreadPool(){ stop = true; cv.notify_all(); for(auto &t: workers) if(t.joinable()) t.join(); }

    void post(std::function<void()> f){
        {
            std::lock_guard<std::mutex> lk(qmut);
            tasks.push(std::move(f));
        }
        cv.notify_one();
    }
private:
    void worker_loop(){
        while(!stop){
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lk(qmut);
                cv.wait(lk, [&]{ return stop || !tasks.empty(); });
                if(stop && tasks.empty()) return;
                job = std::move(tasks.front()); tasks.pop();
            }
            job();
        }
    }
};

// ----- SOA province store -----
struct ProvinceStore {
    size_t N;
    std::vector<int32_t> owner;        // owner id
    std::vector<float> population;
    std::vector<float> infra;
    ProvinceStore(size_t n): N(n), owner(n), population(n), infra(n) {}
};

// Example per-chunk processing
void process_chunk(ProvinceStore &ps, size_t start, size_t count){
    size_t end = std::min(start+count, ps.N);
    for(size_t i=start;i<end;++i){
        // hot path: sequential access to population/infrastructure
        float pop = ps.population[i];
        float prod = ps.infra[i] * 0.1f;
        pop += prod * 0.01f; // simplistic update
        ps.population[i] = pop;
    }
}

int main(){
    const size_t PROV = 100000;
    ProvinceStore ps(PROV);
    // init
    for(size_t i=0;i<PROV;++i){ ps.owner[i]=i%10; ps.population[i]=100.0f; ps.infra[i]=1.0f; }

    ThreadPool pool(std::thread::hardware_concurrency());
    const size_t CHUNK = 512;
    std::atomic<int> remaining(0);

    // simulate one tick
    for(size_t s=0;s<PROV;s+=CHUNK){
        remaining++;
        pool.post([&, s]{
            process_chunk(ps, s, CHUNK);
            remaining--;
        });
    }
    // busy wait (for demo); use condition variable in real code
    while(remaining.load() > 0) std::this_thread::yield();
    // done tick
    return 0;
}
