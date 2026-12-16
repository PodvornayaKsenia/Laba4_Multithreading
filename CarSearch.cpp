#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <random>
#include <cstdint>

using namespace std;

// Данные автомобиля
struct Car {
	string brand;
	uint64_t price;
	unsigned int mileage;
	string body;
	int year;
};

// Критерии поиска
struct Criteria {
	uint64_t min_price;
	uint64_t max_price;
	unsigned int max_mileage;
	int min_year;
};

// Поиск автомобилей
class CarSearch {
	public:
		Car* cars = nullptr;
		bool* serial = nullptr;
		bool* parallel = nullptr;

		unsigned int size;
		unsigned int thread_count;

		Criteria criteria;

		// Создание массивов
		CarSearch(unsigned int size, unsigned int thread_count) {
			this->size = size;
			this->thread_count = thread_count;

			cars = new Car[size];
			serial = new bool[size];
			parallel = new bool[size];
		}

		// Освобождение памяти
		~CarSearch() {
			delete[] cars;
			delete[] serial;
			delete[] parallel;
		}

		// Ручной ввод автомобилей
		void ManualInput() {
			for (unsigned int i = 0; i < size; i++) {
				cout << endl;
				cout << "Car " << i + 1 << endl;

				cout << "Brand: ";
				cin >> cars[i].brand;

				cout << "Price: ";
				cin >> cars[i].price;

				cout << "Mileage: ";
				cin >> cars[i].mileage;

				cout << "Body type: ";
				cin >> cars[i].body;

				cout << "Year: ";
				cin >> cars[i].year;

				if (!cin) {
					return;
				}
			}
		}

		// Случайное заполнение массива
		void RandomInput() {
			string brands[8] = {
				"Toyota",
				"BMW",
				"Lada",
				"Kia",
				"Ford",
				"Audi",
				"Hyundai",
				"Mercedes"
			};

			string bodies[4] = {
				"Sedan",
				"SUV",
				"Hatchback",
				"Coupe"
			};

			random_device rd;
			mt19937 generator(rd());

			uniform_int_distribution<int> brand_dist(0, 7);
			uniform_int_distribution<int> body_dist(0, 3);
			uniform_int_distribution<int> price_dist(300000, 7000000);
			uniform_int_distribution<int> mileage_dist(0, 300000);
			uniform_int_distribution<int> year_dist(2000, 2026);

			for (unsigned int i = 0; i < size; i++) {
				cars[i].brand = brands[brand_dist(generator)];
				cars[i].price = price_dist(generator);
				cars[i].mileage = mileage_dist(generator);
				cars[i].body = bodies[body_dist(generator)];
				cars[i].year = year_dist(generator);
			}
		}

		// Ввод критериев поиска
		void InputCriteria() {
			cout << endl;

			cout << "Minimum price: ";
			cin >> criteria.min_price;

			cout << "Maximum price: ";
			cin >> criteria.max_price;

			cout << "Maximum mileage: ";
			cin >> criteria.max_mileage;

			cout << "Minimum year: ";
			cin >> criteria.min_year;
		}

		// Проверка соответствия критериям
		bool Check(const Car& car) {
			if (car.price < criteria.min_price) {
				return false;
			}

			if (car.price > criteria.max_price) {
				return false;
			}

			if (car.mileage > criteria.max_mileage) {
				return false;
			}

			if (car.year < criteria.min_year) {
				return false;
			}

			return true;
		}

		// Поиск на участке массива
		void Search(unsigned int begin, unsigned int end, bool* result) {
			for (unsigned int i = begin; i < end; i++) {
				result[i] = Check(cars[i]);
			}
		}

		// Последовательный поиск
		double SerialSearch() {
			chrono::steady_clock::time_point start =
				chrono::steady_clock::now();

			Search(0, size, serial);

			chrono::steady_clock::time_point finish =
				chrono::steady_clock::now();

			return chrono::duration<double, milli>(
				finish - start
			).count();
		}

		// Многопоточный поиск
		double ParallelSearch() {
			thread* threads = new thread[thread_count];

			unsigned int part = size / thread_count;
			unsigned int remainder = size % thread_count;

			unsigned int begin = 0;
			unsigned int end = 0;

			chrono::steady_clock::time_point start =
				chrono::steady_clock::now();

			for (unsigned int i = 0; i < thread_count; i++) {
				end = begin + part;

				if (i < remainder) {
					end++;
				}

				threads[i] = thread(
					&CarSearch::Search, this, begin, end, parallel
				);

				begin = end;
			}

			for (unsigned int i = 0; i < thread_count; i++) {
				threads[i].join();
			}

			chrono::steady_clock::time_point finish =
				chrono::steady_clock::now();

			delete[] threads;

			return chrono::duration<double, milli>(
				finish - start
			).count();
		}

		// Сравнение результатов поиска
		bool CompareResults() {
			for (unsigned int i = 0; i < size; i++) {
				if (serial[i] != parallel[i]) {
					return false;
				}
			}

			return true;
		}

		// Вывод данных автомобиля
		void PrintCar(const Car& car) {
			cout << car.brand << " | "
				<< car.price << " | "
				<< car.mileage << " | "
				<< car.body << " | "
				<< car.year << endl;
		}

		// Вывод найденных автомобилей
		void PrintResults() {
			int count = 0;

			cout << endl;
			cout << "Search results:" << endl;

			cout << "Brand | Price | Mileage | Body | Year" << endl;

			for (unsigned int i = 0; i < size; i++) {
				if (parallel[i]) {
					PrintCar(cars[i]);
					count++;
				}
			}

			if (count == 0) {
				cout << "No cars found" << endl;
			}

			cout << endl;
			cout << "Found: " << count << endl;
		}

		// Сравнение производительности
		void Benchmark() {
			double serial_time = SerialSearch();
			double parallel_time = ParallelSearch();

			PrintResults();

			cout << endl;
			cout << "Serial time: "
				<< serial_time << " ms" << endl;

			cout << "Parallel time: "
				<< parallel_time << " ms" << endl;

			if (parallel_time > 0) {
				cout << "Speedup: "
					<< serial_time / parallel_time << endl;
			}

			cout << "Results match: "
				<< boolalpha << CompareResults() << endl;
		}
};

int main() {
	unsigned int size;
	unsigned int thread_count;
	int choice;

	cout << "Number of cars: ";
	cin >> size;

	cout << "Number of threads: ";
	cin >> thread_count;

	if (!cin || size == 0 || size > 10000000 ||
		thread_count == 0 || thread_count > size ||
		thread_count > 256) {
		cout << "Invalid input" << endl;
		return 1;
	}

	CarSearch search(size, thread_count);

	cout << endl;
	cout << "1. Manual input" << endl;
	cout << "2. Random input" << endl;
	cout << "Choice: ";
	cin >> choice;

	switch (choice) {
		case 1: {
			search.ManualInput();
			break;
		}

		case 2: {
			search.RandomInput();
			break;
		}

		default: {
			cout << "Invalid choice" << endl;
			return 1;
		}
	}

	if (!cin) {
		cout << "Invalid car data" << endl;
		return 1;
	}

	search.InputCriteria();

	if (!cin || search.criteria.min_price > search.criteria.max_price ||
		search.criteria.min_year <= 0) {
		cout << "Invalid criteria" << endl;
		return 1;
	}

	search.Benchmark();

	return 0;
}