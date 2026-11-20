// #pragma once
// #include "xtd/threading/Thread.h"
// #include "xtd/threading/Mutex.h"
// #include "xtd/threading/SharedMutex.h"
// #include "xtd/threading/Condition.h"
// #include "xtd/containers/Vector.h"
// #include "xtd/containers/Deque.h"
// #include "xtd/containers/String.h"
// #include "xtd/memory/UniquePtr.h"
// #include "xtd/time/SteadyClock.h"

// namespace xtd::threading {
// 	template<typename CallableType>
// 	class MinimalThreadPool {
// 	public:
// 		using Lock = UniqueLock<Mutex>;

// 	private:
// 		xtd::containers::Vector<Thread> _threads;
// 		xtd::containers::Deque<CallableType> _tasks;
// 		mutable xtd::threading::Mutex _taskMutex;
// 		xtd::threading::Condition _threadWakeUp;
// 		xtd::threading::Condition _taskFinished;
// 		xtd::threading::Condition _threadExited;

// 		// std::ostream* _errorStream = nullptr;

// 		size_t _threadAmountToRun;
// 		size_t _workingThreadCount;
// 		size_t _activeThreadCount;

// #ifndef NODEBUG
// 		enum class ThreadState {
// 			Waiting,
// 			Working,
// 			Inactive,
// 			CatchingError,
// 		};

// 		struct ErrorInfo {
// 			xtd::containers::String what;
// 			xtd::time::SteadyClock::TimePoint timestamp;
// 		};

// 		struct ThreadInfo {
// 			xtd::threading::Thread::Id id;
// 			ThreadState state;
// 			uintptr_t waitingOn;  // Track locked mutex address
// 			xtd::containers::Vector<ErrorInfo> errors;
// 			xtd::memory::UniquePtr<xtd::threading::SharedMutex> mutex;
// 		};

// 		xtd::containers::Vector<ThreadInfo> _threadStates;
// #endif

// 	public:
// 		MinimalThreadPool() noexcept = default;
// 		MinimalThreadPool(const MinimalThreadPool&) = delete;
// 		MinimalThreadPool& operator=(const MinimalThreadPool&) = delete;
// 		MinimalThreadPool(MinimalThreadPool&&) = delete;
// 		MinimalThreadPool& operator=(MinimalThreadPool&&) = delete;

// 		~MinimalThreadPool() {
// 			destroy();
// 		}

// 		inline Lock init(size_t threadCount) {
// 			return init(threadCount, lock());
// 		}

// 		Lock init(size_t threadCount, Lock&& lock) {
// 			lock = destroy(std::move(lock));
// 			// _errorStream = &errorStream;
// 			_threads.resize(threadCount);
// 			_threadAmountToRun = threadCount;
// 			_activeThreadCount = 0;
// 			_workingThreadCount = 0;

// #ifndef NODEBUG
// 			_threadStates.resize(threadCount);
// 			// _stateMutexes.resize(threadCount);
// #endif
// 			for(size_t i = 0; i < _threads.size(); ++i) {
// #ifndef NODEBUG
// 				_threadStates[i].id = _threads[i].get_id();
// 				_threadStates[i].state = ThreadState::Inactive;
// 				_threadStates[i].mutex = xtd::memory::UniquePtr<xtd::threading::SharedMutex>::make();
// #endif
// 				_threads[i].create([this, i](){ threadLoop(i); });
// 			}
			
// 			return lock;
// 		}

// 		inline Lock destroy() {
// 			return destroy(lock());
// 		}

// 		Lock destroy(Lock&& lock) {
// 			// if(_errorStream == nullptr) return std::move(lock);
// 			// _threadAmountToRun = 0;
// 			// _threadWakeUp.notify_all();
// 			// _threadExited.wait(lock, [this](){ return _activeThreadCount == 0; });

// 			// for(size_t i = 0; i < _threads.size(); ++i) _threads[i].join();
// 			// _threads.clear();
// 			// _errorStream = nullptr;

// 			return lock;
// 		}

// 		// Locks task submission
// 		inline Lock lock() const {
// 			Lock lock(_taskMutex);
// 			return lock;
// 		}

// 		// Locks task submission and waits until threads finish current tasks they are performing
// 		inline Lock wait() {
// 			return wait(lock());
// 		}

// 		// Wait until all tasks in the queue are complete
// 		inline Lock waitIdle() {
// 			return waitIdle(lock());
// 		}

// 		//flushes the task queue
// 		inline Lock flush() {
// 			return flush(lock());
// 		}

// 		// Locks task submission and waits until threads finish current tasks they are performing
// 		inline Lock wait(Lock&& lock) {
// 			_taskFinished.wait(lock, [this](){ return _workingThreadCount == 0; });
// 			return lock;
// 		}

// 		// Wait until all tasks in the queue are complete
// 		inline Lock waitIdle(Lock&& lock) {
// 			_taskFinished.wait(lock, [this](){ return _tasks.empty() && _workingThreadCount == 0; });
// 			return lock;
// 		}

// 		//flushes the task queue
// 		inline Lock flush(Lock&& lock) {
// 			_tasks.clear();
// 			return lock;
// 		}

// 		template<typename Task>
// 		inline Lock pushTask(Task&& task) {
// 			return pushTask(std::forward<Task>(task), lock());
// 		}

// 		template<typename Task>
// 		inline Lock pushTask(Task&& task, Lock&& lock) {
// 			if constexpr (std::is_invocable_v<Task>) {
// 				_tasks.push_back([task = std::forward<Task>(task), this](size_t threadIndex) {
// 					(void)threadIndex;
// 					task();
// 					});
// 				_threadWakeUp.notify_one();
// 			}
// 			else if constexpr (std::is_invocable_v<Task, size_t>) {
// 				_tasks.push_back(std::forward<Task>(task));
// 				_threadWakeUp.notify_one();
// 			}
// 			else {
// 				static_assert(
// 					std::is_invocable_v<Task> || std::is_invocable_v<Task, size_t>,
// 					"Task must be callable as either void() or void(size_t)"
// 					);
// 			}
// 			return lock;
// 		}

// 		template<typename Task>
// 		inline Lock pushPriorityTask(Task&& task) {
// 			return pushPriorityTask(std::forward<Task>(task), lock());
// 		}

// 		template<typename Task>
// 		inline Lock pushPriorityTask(Task&& task, Lock&& lock) {
// 			if constexpr (std::is_invocable_v<Task>) {
// 				_tasks.push_front([task = std::forward<Task>(task), this](size_t threadIndex) {
// 					(void)threadIndex;
// 					task();
// 					});
// 				_threadWakeUp.notify_one();
// 			}
// 			else if constexpr (std::is_invocable_v<Task, size_t>) {
// 				_tasks.push_front(std::forward<Task>(task));
// 				_threadWakeUp.notify_one();
// 			}
// 			else {
// 				static_assert(
// 					std::is_invocable_v<Task> || std::is_invocable_v<Task, size_t>,
// 					"Task must be callable as either void() or void(size_t)"
// 					);
// 			}
// 			return lock;
// 		}

// 		template<typename TaskContainer>
// 		inline Lock pushTasks(const TaskContainer& tasks) {		
// 			return pushTasks(tasks, lock());
// 		}

// 		template<typename TaskContainer>
// 		inline Lock pushTasks(const TaskContainer& tasks, Lock&& lock) {
// 			for(size_t i = 0; i < tasks.size(); ++i) lock = pushTask(tasks[i], std::move(lock));			
// 			return lock;
// 		}

// 		template<typename TaskContainer>
// 		inline Lock pushPriorityTasks(const TaskContainer& tasks) {		
// 			return pushPriorityTasks(tasks, lock());
// 		}

// 		template<typename TaskContainer>
// 		inline Lock pushPriorityTasks(const TaskContainer& tasks, Lock&& lock) {
// 			for(size_t i = 0; i < tasks.size(); ++i) lock = pushPriorityTask(tasks[i], std::move(lock));			
// 			return lock;
// 		}

// 		inline Lock resize(size_t newSize) {
// 			return resize(newSize, lock());
// 		}

// 		inline Lock grow(size_t newSize) {
// 			return grow(newSize, lock());
// 		}

// 		inline Lock shrink(size_t newSize) {
// 			return shrink(newSize, lock());
// 		}

// 		inline Lock size(size_t& result) const {
// 			return size(result, lock());
// 		}

// 		inline Lock size(size_t& result, Lock&& lock) const {
// 			result = _threads.size();
// 			return lock;
// 		}

// 		inline Lock resize(size_t newSize, Lock&& lock) {
// 			if(newSize > _threads.size()) return grow(newSize, std::move(lock));
// 			else if(newSize < _threads.size()) return shrink(newSize, std::move(lock));
// 			return lock;
// 		}

// 		Lock grow(size_t newSize, Lock&& lock) {
// 			size_t oldSize = _threads.size();
// 			_threads.resize(newSize);
// 			_threadAmountToRun = newSize;
// 			for(size_t i = oldSize; i < _threads.size(); ++i) _threads[i] = std::thread([this, i](){ threadLoop(i); });
// 			return lock;
// 		}

// 		Lock shrink(size_t newSize, Lock&& lock) {
// 			_threadAmountToRun = newSize;
// 			_threadWakeUp.notify_all();
// 			_threadExited.wait(lock, [&](){ return _activeThreadCount == newSize; });
// 			for(size_t i = newSize; i < _threads.size(); ++i) _threads[i].join();
// 			_threads.resize(newSize);
// 			return lock;
// 		}

// 		inline size_t getActiveThreadCount() const {			
// 			auto lock = this->lock();
// 			return _activeThreadCount;
// 		}

// 		inline size_t getWorkingThreadCount() const {			
// 			auto lock = this->lock();
// 			return _workingThreadCount;
// 		}

// 		inline size_t getThreadCount() const {
// 			auto lock = this->lock();
// 			return _workingThreadCount;
// 		}

// 	private:

// 		void threadLoop(size_t threadIndex) {
// 			auto lock = this->lock();
// #ifndef NODEBUG
// 			auto& threadInfo = _threadStates[threadIndex];
// 			auto& threadInfoMutex = *_stateMutexes[threadIndex];
// 			threadInfoMutex.lock();
// 			threadInfo.waitingOn = reinterpret_cast<uintptr_t>(&_taskMutex);
// 			threadInfo.state = ThreadState::Inactive;
// 			threadInfoMutex.unlock();
// #endif
// 			++_activeThreadCount;
// 			while(true) {
// #ifndef NODEBUG
// 				threadInfoMutex.lock();
// 				threadInfo.state = ThreadState::Waiting;
// 				threadInfoMutex.unlock();
// #endif
// 				_threadWakeUp.wait(lock, [&](){ return !_tasks.empty() || _threadAmountToRun <= threadIndex; });
// 				if(_threadAmountToRun <= threadIndex) break;
// 				std::function task = _tasks.front();
// 				_tasks.pop_front();
// 				++_workingThreadCount;
// 				lock.unlock();
// #ifndef NODEBUG
// 				threadInfoMutex.lock();
// 				threadInfo.state = ThreadState::Working;
// 				threadInfo.waitingOn = 0;
// 				threadInfoMutex.unlock();
// #endif
// 				try {
// 					task(threadIndex);
// 					lock.lock();
// #ifndef NODEBUG
// 					threadInfoMutex.lock();
// 					threadInfo.waitingOn = reinterpret_cast<uintptr_t>(&_taskMutex);
// 					threadInfoMutex.unlock();
// #endif
// 				} catch(const std::exception& e) {
// 					lock.lock();
// #ifndef NODEBUG
// 					threadInfoMutex.lock();
// 					threadInfo.state = ThreadState::CatchingError;
// 					threadInfo.waitingOn = reinterpret_cast<uintptr_t>(&_taskMutex);
// 					threadInfo.errors.push_back(ErrorInfo{.what = e.what(), .timestamp = std::chrono::steady_clock::now()});
// 					threadInfoMutex.unlock();
// #endif
// 					*_errorStream << e.what() << std::endl;
// 				}
// 				--_workingThreadCount;
// 				_taskFinished.notify_all();
// 			}
// 			--_activeThreadCount;
// #ifndef NODEBUG
// 			threadInfoMutex.lock();
// 			threadInfo.state = ThreadState::Inactive;
// 			threadInfoMutex.unlock();
// #endif
// 			_threadExited.notify_all();
// 		}
// 	};
// }

