use rand::Rng;
use std::error::Error;
use std::io;
use std::sync::Mutex;
use std::thread;
use std::time::Duration;

const COUNT: usize = 5;

struct Philosopher {
    id: usize,
    meals: usize,
}

struct DiningPhilosophers {
    forks: [Mutex<()>; COUNT],
    print_mutex: Mutex<()>,
    meal_count: usize,
}

impl DiningPhilosophers {
    fn new(meal_count: usize) -> Self {
        Self {
            forks: std::array::from_fn(|_| Mutex::new(())),
            print_mutex: Mutex::new(()),
            meal_count,
        }
    }

    fn print(&self, id: usize, message: &str) {
        let _guard = self.print_mutex.lock().expect("Print mutex poisoned");
        println!("Philosopher {}: {}", id + 1, message);
    }

    fn think(&self, id: usize, time: u64) {
        self.print(id, "thinking");
        thread::sleep(Duration::from_millis(time));
    }

    fn eat(&self, philosopher: &mut Philosopher, time: u64) {
        let id = philosopher.id;
        let left = id;
        let right = (id + 1) % COUNT;
        self.print(id, "hungry");
        {
            let _first = self.forks[left.min(right)].lock().expect("Fork poisoned");
            let _second = self.forks[left.max(right)].lock().expect("Fork poisoned");
            self.print(id, "took both forks");
            self.print(id, "eating");
            thread::sleep(Duration::from_millis(time));
            philosopher.meals += 1;
            self.print(id, "finished eating");
        }
        self.print(id, "released forks");
    }

    fn live(&self, philosopher: &mut Philosopher) {
        let mut generator = rand::thread_rng();
        for _ in 0..self.meal_count {
            self.think(philosopher.id, generator.gen_range(100..=500));
            self.eat(philosopher, generator.gen_range(100..=300));
        }
        self.print(philosopher.id, "finished dinner");
    }

    fn run(&self) {
        let mut philosophers: [Philosopher; COUNT] = std::array::from_fn(|id| Philosopher { id, meals: 0 });
        thread::scope(|scope| {
            for philosopher in &mut philosophers {
                scope.spawn(move || self.live(philosopher));
            }
        });
        println!("\nResults:");
        for philosopher in &philosophers {
            println!("Philosopher {} ate {} times", philosopher.id + 1, philosopher.meals);
        }
        println!("Dinner completed");
    }
}

fn main() -> Result<(), Box<dyn Error>> {
    println!("Enter meal count:");
    let mut line = String::new();
    io::stdin().read_line(&mut line)?;
    let meal_count: usize = line.trim().parse()?;
    if meal_count == 0 || meal_count > 1000 { return Err("Incorrect meal count".into()); }
    DiningPhilosophers::new(meal_count).run();
    Ok(())
}
