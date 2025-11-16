#ifndef FRAME_LIMITER_HPP
#define FRAME_LIMITER_HPP

#include <cstdint>
#include <chrono>
#include <thread>

class FPSLimiter
{
	using clock_t = std::chrono::high_resolution_clock;
	using time_point_t = std::chrono::time_point<clock_t>;
	using duration_t = std::chrono::duration<double>;
public:
	inline FPSLimiter(uint32_t limit)
        : _limit(limit), 
        _last(clock_t::now()),
        _fps_start(clock_t::now()),
        _interval(limit > 0 ? 1.0 / limit : 0),
        _adjustment(duration_t::zero())
    {}

	inline void delay() {
        std::lock_guard<std::mutex> lock(_mtx);
        time_point_t now = clock_t::now();
        duration_t elapsed = now - _last;
        duration_t wait_time = _interval - elapsed;
        if (wait_time > duration_t::zero()) {
            wait_time -= _adjustment;
            if (wait_time < duration_t::zero())
                wait_time = duration_t::zero();
            // 时间不足 0.2ms 时留给busy wait等待
            if (wait_time > std::chrono::microseconds(200))
                std::this_thread::sleep_for(wait_time);

            // 记录sleep误差
            auto actual = clock_t::now() - now; // 实际睡眠时间
            auto error = actual - wait_time;  // 误差时间
            // 指数移动平均(EMA), 平滑误差
            const double alpha = 0.05;     // 学习率（越小越平稳）
            _adjustment = _adjustment * (1.0 - alpha) + error * alpha;

            // 微调: 忙等待以获得更高精度
            while (clock_t::now() - _last < _interval);
        }
        _last = clock_t::now();

        // 更新当前帧
        _count++;
        now = clock_t::now();
        elapsed = now - _fps_start;
        // 每秒更新一次 FPS
        if (elapsed >= std::chrono::seconds(1)) {
            _fps = _count / elapsed.count();
            _count = 0;
            _fps_start = now;
        }
	}

    inline double fps() {
        return _fps;
    }
private:
    std::mutex _mtx;
    uint32_t _limit = 60;	// 限制帧数
    uint32_t _count = 0;    // 帧计数
	double _fps = 0;	// 当前帧数
	time_point_t _last;	// 帧开始时间
	time_point_t _fps_start;	// 帧统计开始时间
    duration_t _interval;   // 帧应该等待的时间
    duration_t _adjustment; // sleep误差补偿时间
};

#endif // FRAME_LIMITER_HPP