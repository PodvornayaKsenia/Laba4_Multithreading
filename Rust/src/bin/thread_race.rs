use criterion::Criterion;
use rand::{rngs::StdRng, Rng, SeedableRng};
use std::io;
use std::sync::atomic::{AtomicBool, AtomicU8, AtomicUsize, Ordering};
use std::sync::{Barrier, Condvar, Mutex};
use std::thread;
use std::time::Instant;

struct Semaphore {
    count: Mutex<usize>,
    cv: Condvar,
}

impl Semaphore {
    fn new() -> Self {
        Self { count: Mutex::new(1), cv: Condvar::new() }
    }

    fn lock(&self) {
        let count = self.count.lock().expect("Semaphore poisoned");
        let mut count = self.cv.wait_while(count, |count| *count == 0)
            .expect("Semaphore poisoned");
        *count -= 1;
    }

    fn unlock(&self) {
        *self.count.lock().expect("Semaphore poisoned") += 1;
        self.cv.notify_one();
    }
}

struct SpinLock {
    flag: AtomicBool,
    yield_cpu: bool,
}

impl SpinLock {
    fn new(yield_cpu: bool) -> Self {
        Self { flag: AtomicBool::new(false), yield_cpu }
    }

    fn lock(&self) {
        while self.flag.swap(true, Ordering::Acquire) {
            if self.yield_cpu {
                thread::yield_now();
            } else {
                std::hint::spin_loop();
            }
        }
    }

    fn unlock(&self) {
        self.flag.store(false, Ordering::Release);
    }
}

struct Monitor {
    mutex: Mutex<()>,
}

impl Monitor {
    fn write(&self, buffer: &[AtomicU8], pos: &AtomicUsize, symbol: u8) {
        let _guard = self.mutex.lock().expect("Monitor poisoned");
        write_symbol(buffer, pos, symbol);
    }
}

fn write_symbol(buffer: &[AtomicU8], pos: &AtomicUsize, symbol: u8) {
    let index = pos.fetch_add(1, Ordering::Relaxed);
    buffer[index].store(symbol, Ordering::Relaxed);
}

struct ThreadRace {
    buffer: Vec<AtomicU8>,
    pos: AtomicUsize,
    thread_count: usize,
    symbol_count: usize,
    mutex: Mutex<()>,
    semaphore: Semaphore,
    barrier: Barrier,
    spin_lock: SpinLock,
    spin_wait: SpinLock,
    monitor: Monitor,
}

impl ThreadRace {
    fn new(thread_count: usize, symbol_count: usize) -> Self {
        Self {
            buffer: (0..thread_count * symbol_count).map(|_| AtomicU8::new(0)).collect(),
            pos: AtomicUsize::new(0),
            thread_count,
            symbol_count,
            mutex: Mutex::new(()),
            semaphore: Semaphore::new(),
            barrier: Barrier::new(thread_count),
            spin_lock: SpinLock::new(false),
            spin_wait: SpinLock::new(true),
            monitor: Monitor { mutex: Mutex::new(()) },
        }
    }

    fn run_thread(&self, method: usize, id: usize) {
        let mut generator = StdRng::seed_from_u64(100 + id as u64);
        self.barrier.wait();
        for _ in 0..self.symbol_count {
            let symbol = generator.gen_range(33..=126);
            match method {
                0 => {
                    let _guard = self.mutex.lock().expect("Mutex poisoned");
                    write_symbol(&self.buffer, &self.pos, symbol);
                }
                1 => {
                    self.semaphore.lock();
                    write_symbol(&self.buffer, &self.pos, symbol);
                    self.semaphore.unlock();
                }
                2 => {
                    self.barrier.wait();
                    write_symbol(&self.buffer, &self.pos, symbol);
                }
                3 => {
                    self.spin_lock.lock();
                    write_symbol(&self.buffer, &self.pos, symbol);
                    self.spin_lock.unlock();
                }
                4 => {
                    self.spin_wait.lock();
                    write_symbol(&self.buffer, &self.pos, symbol);
                    self.spin_wait.unlock();
                }
                5 => self.monitor.write(&self.buffer, &self.pos, symbol),
                _ => unreachable!(),
            }
        }
    }

    fn run(&self, method: usize) -> f64 {
        self.pos.store(0, Ordering::Relaxed);
        let start = Instant::now();
        thread::scope(|scope| {
            for id in 0..self.thread_count {
                scope.spawn(move || self.run_thread(method, id));
            }
        });
        start.elapsed().as_secs_f64() * 1000.0
    }

    fn print(&self) {
        let result: String = self.buffer.iter().take(120)
            .map(|symbol| symbol.load(Ordering::Relaxed) as char).collect();
        println!("{}", result);
        println!("Symbols: {}", self.pos.load(Ordering::Relaxed));
    }
}

fn read_number(prompt: &str) -> Result<usize, Box<dyn std::error::Error>> {
    println!("{}", prompt);
    let mut line = String::new();
    io::stdin().read_line(&mut line)?;
    Ok(line.trim().parse()?)
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let thread_count = read_number("Enter thread count:")?;
    let symbol_count = read_number("Enter symbol count:")?;
    if !(1..=256).contains(&thread_count) || !(1..=1_000_000).contains(&symbol_count) {
        return Err("Incorrect input".into());
    }
    let race = ThreadRace::new(thread_count, symbol_count);
    let names = ["Mutex", "Semaphore", "Barrier", "SpinLock", "SpinWait", "Monitor"];
    for (method, name) in names.iter().enumerate() {
        println!("\n{}", name);
        let time = race.run(method);
        race.print();
        println!("Time: {:.6} ms", time);
    }
    if std::env::args().any(|arg| arg == "--quick") {
        return Ok(());
    }
    let mut criterion = Criterion::default().sample_size(10)
        .warm_up_time(std::time::Duration::from_secs(1))
        .measurement_time(std::time::Duration::from_secs(2))
        .without_plots();
    let mut group = criterion.benchmark_group("ThreadRace");
    for (method, name) in names.iter().enumerate() {
        group.bench_function(*name, |b| {
            b.iter(|| {
                race.run(method);
                assert_eq!(race.pos.load(Ordering::Relaxed), race.buffer.len());
                criterion::black_box(&race.buffer);
            });
        });
    }
    group.finish();
    criterion.final_summary();
    Ok(())
}
