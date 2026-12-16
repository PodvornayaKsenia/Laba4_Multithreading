#include <iostream>
#include <string>
#include <thread>
#include <mutex>
#include <chrono>
#include <random>

using namespace std;

// Данные философа
struct Philosopher {
	int id;
	int meals = 0;
};

// Обедающие философы
class DiningPhilosophers {
	public:
		Philosopher philosophers[5];

		mutex forks[5];
		mutex print_mutex;

		thread threads[5];

		int meal_count;

		// Инициализация философов
		DiningPhilosophers(int meal_count) {
			this->meal_count = meal_count;

			for (int i = 0; i < 5; i++) {
				philosophers[i].id = i;
			}
		}

		// Синхронизированный вывод сообщений
		void Print(int id, const string& message) {
			lock_guard<mutex> lock(print_mutex);

			cout << "Philosopher " << id << ": "
				<< message << endl;
		}

		// Размышление философа
		void Think(int id, int time) {
			Print(id, "thinking");

			this_thread::sleep_for(
				chrono::milliseconds(time)
			);
		}

		// Захват вилок и еда
		void Eat(int id, int time) {
			int left = id;
			int right = (id + 1) % 5;

			Print(id, "hungry");

			{
				scoped_lock<mutex, mutex> lock(
					forks[left], forks[right]
				);

				Print(id, "took forks " +
					to_string(left) + " and " +
					to_string(right));

				Print(id, "eating");

				this_thread::sleep_for(
					chrono::milliseconds(time)
				);

				philosophers[id].meals++;

				Print(id, "finished eating");
			}

			Print(id, "released forks");
		}

		// Цикл жизни философа
		void Live(int id) {
			random_device rd;
			mt19937 generator(rd());

			uniform_int_distribution<int> think_dist(100, 500);
			uniform_int_distribution<int> eat_dist(100, 300);

			for (int i = 0; i < meal_count; i++) {
				Think(id, think_dist(generator));
				Eat(id, eat_dist(generator));
			}

			Print(id, "finished dinner");
		}

		// Запуск всех философов
		void Run() {
			for (int i = 0; i < 5; i++) {
				threads[i] = thread(
					&DiningPhilosophers::Live, this, i
				);
			}

			for (int i = 0; i < 5; i++) {
				threads[i].join();
			}
		}

		// Вывод результатов обеда
		void PrintResults() {
			cout << endl;
			cout << "Dinner results:" << endl;

			for (int i = 0; i < 5; i++) {
				cout << "Philosopher "
					<< philosophers[i].id
					<< " ate "
					<< philosophers[i].meals
					<< " times" << endl;
			}

			cout << endl;
			cout << "Dinner completed" << endl;
		}
};

int main() {
	int meal_count;

	cout << "Number of meals per philosopher: ";
	cin >> meal_count;

	if (!cin || meal_count <= 0) {
		cout << "Invalid input" << endl;
		return 1;
	}

	DiningPhilosophers dinner(meal_count);

	dinner.Run();
	dinner.PrintResults();

	return 0;
}