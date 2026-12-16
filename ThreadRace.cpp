#include <iostream>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <chrono>
#include <random>
#include <string>
#include <benchmark/benchmark.h>

using namespace std;

// Семафор
class Semaphore {
	public:
		mutex mtx;
		condition_variable cv;
		int count = 1;

		// Захват семафора
		void Lock() {
			unique_lock<mutex> lock(mtx);

			cv.wait(lock, [this]() {
				return count > 0;
			});

			count--;
		}

		// Освобождение семафора
		void Unlock() {
			{
				lock_guard<mutex> lock(mtx);
				count++;
			}

			cv.notify_one();
		}
};

// Барьер
class Barrier {
	public:
		mutex mtx;
		condition_variable cv;
		int total;
		int count = 0;
		int generation = 0;

		// Инициализация барьера
		Barrier(int total) {
			this->total = total;
		}

		// Ожидание всех потоков
		void Wait() {
			unique_lock<mutex> lock(mtx);
			int current = generation;

			count++;

			if (count == total) {
				count = 0;
				generation++;
				cv.notify_all();
			}
			else {
				cv.wait(lock, [this, current]() {
					return generation != current;
				});
			}
		}
};

// Активное ожидание
class SpinLock {
	public:
		atomic_flag flag = ATOMIC_FLAG_INIT;

		// Захват блокировки
		void Lock() {
			while (flag.test_and_set(memory_order_acquire)) {
			}
		}

		// Снятие блокировки
		void Unlock() {
			flag.clear(memory_order_release);
		}
};

// Ожидание с уступкой процессора
class SpinWait {
	public:
		atomic_flag flag = ATOMIC_FLAG_INIT;

		// Захват блокировки
		void Lock() {
			while (flag.test_and_set(memory_order_acquire)) {
				this_thread::yield();
			}
		}

		// Снятие блокировки
		void Unlock() {
			flag.clear(memory_order_release);
		}
};

// Монитор
class Monitor {
	public:
		mutex mtx;
		condition_variable cv;
		bool busy = false;

		// Защищённая запись символа
		void Write(char* buffer, atomic<int>& pos, char symbol) {
			unique_lock<mutex> lock(mtx);

			cv.wait(lock, [this]() {
				return !busy;
			});

			busy = true;
			lock.unlock();

			buffer[pos++] = symbol;

			lock.lock();
			busy = false;
			lock.unlock();

			cv.notify_one();
		}
};

// Гонка потоков
class ThreadRace {
	public:
		mutex mtx;
		Semaphore semaphore;
		Barrier barrier;
		SpinLock spin_lock;
		SpinWait spin_wait;
		Monitor monitor;

		char* buffer = nullptr;
		atomic<int> pos{0};

		int thread_count;
		int symbol_count;
		int total;

		// Инициализация гонки потоков
		ThreadRace(int thread_count, int symbol_count)
			: barrier(thread_count) {
			this->thread_count = thread_count;
			this->symbol_count = symbol_count;

			total = thread_count * symbol_count;
			buffer = new char[total];
		}

		// Освобождение памяти
		~ThreadRace() {
			delete[] buffer;
		}

		// Работа отдельного потока
		void RunThread(int method, int id) {
			mt19937 generator(100 + id);
			uniform_int_distribution<int> dist(33, 126);

			barrier.Wait();

			for (int i = 0; i < symbol_count; i++) {
				char symbol = static_cast<char>(dist(generator));

				switch (method) {
					// Мьютекс
					case 1: {
						lock_guard<mutex> lock(mtx);
						buffer[pos++] = symbol;
						break;
					}

					// Семафор
					case 2: {
						semaphore.Lock();
						buffer[pos++] = symbol;
						semaphore.Unlock();
						break;
					}

					// Барьер
					case 3: {
						barrier.Wait();
						buffer[pos++] = symbol;
						break;
					}

					// Активное ожидание
					case 4: {
						spin_lock.Lock();
						buffer[pos++] = symbol;
						spin_lock.Unlock();
						break;
					}

					// Ожидание с уступкой
					case 5: {
						spin_wait.Lock();
						buffer[pos++] = symbol;
						spin_wait.Unlock();
						break;
					}

					// Монитор
					case 6: {
						monitor.Write(buffer, pos, symbol);
						break;
					}
				}
			}
		}

		// Запуск и замер времени
		double Run(int method) {
			pos = 0;

			thread* threads = new thread[thread_count];

			chrono::steady_clock::time_point start =
				chrono::steady_clock::now();

			for (int i = 0; i < thread_count; i++) {
				threads[i] = thread(
					&ThreadRace::RunThread, this, method, i
				);
			}

			for (int i = 0; i < thread_count; i++) {
				threads[i].join();
			}

			chrono::steady_clock::time_point finish =
				chrono::steady_clock::now();

			delete[] threads;

			return chrono::duration<double, milli>(
				finish - start
			).count();
		}

		// Вывод содержимого буфера
		void Print() {
			int limit = total;

			if (limit > 120) {
				limit = 120;
			}

			for (int i = 0; i < limit; i++) {
				cout << buffer[i];
			}

			cout << endl;
			cout << "Symbols: " << pos.load() << endl;
		}

		// Проверка всех методов
		void Test() {
			string names[6] = {
				"Mutex",
				"Semaphore",
				"Barrier",
				"SpinLock",
				"SpinWait",
				"Monitor"
			};

			for (int i = 0; i < 6; i++) {
				cout << endl;
				cout << names[i] << endl;

				double time = Run(i + 1);

				Print();

				cout << "Time: " << time << " ms" << endl;
			}
		}
};

// Измерение производительности
void RunBenchmark(benchmark::State& state,
	ThreadRace* race, int method) {

	while (state.KeepRunning()) {
		race->Run(method);

		if (race->pos.load() != race->total) {
			state.SkipWithError("Incorrect symbol count");
			break;
		}

		benchmark::DoNotOptimize(race->buffer);
		benchmark::ClobberMemory();
	}
}

int main(int argc, char** argv) {
	int thread_count;
	int symbol_count;

	benchmark::Initialize(&argc, argv);

	if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
		return 1;
	}

	cout << "Enter thread count: ";
	cin >> thread_count;

	cout << "Enter symbol count: ";
	cin >> symbol_count;

	if (!cin || thread_count <= 0 || thread_count > 256 ||
		symbol_count <= 0 || symbol_count > 1000000) {

		cout << "Incorrect input" << endl;
		return 1;
	}

	ThreadRace race(thread_count, symbol_count);

	cout << endl;
	cout << "Thread race results:" << endl;

	race.Test();

	string names[6] = {
		"Mutex",
		"Semaphore",
		"Barrier",
		"SpinLock",
		"SpinWait",
		"Monitor"
	};

	for (int i = 0; i < 6; i++) {
		benchmark::RegisterBenchmark(
			names[i].c_str(),
			RunBenchmark,
			&race,
			i + 1
		)->UseRealTime()
		 ->Unit(benchmark::kMillisecond)
		 ->Repetitions(3);
	}

	cout << endl;
	cout << "Benchmark results:" << endl;

	benchmark::RunSpecifiedBenchmarks();
	benchmark::Shutdown();

	return 0;
}