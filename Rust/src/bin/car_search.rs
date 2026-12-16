use rand::Rng;
use std::error::Error;
use std::io;
use std::thread;
use std::time::Instant;

struct Car {
    brand: String,
    price: u64,
    mileage: u32,
    body: String,
    year: i32,
}

struct Criteria {
    min_price: u64,
    max_price: u64,
    max_mileage: u32,
    min_year: i32,
}

fn read_line(prompt: &str) -> Result<String, Box<dyn Error>> {
    println!("{}", prompt);
    let mut line = String::new();
    io::stdin().read_line(&mut line)?;
    Ok(line)
}

fn manual_input(size: usize) -> Result<Vec<Car>, Box<dyn Error>> {
    let mut cars = Vec::with_capacity(size);
    for i in 0..size {
        let line = read_line(&format!("Car {} (brand price mileage body year):", i + 1))?;
        let fields: Vec<&str> = line.split_whitespace().collect();
        if fields.len() != 5 {
            return Err("Expected five car attributes".into());
        }
        cars.push(Car {
            brand: fields[0].to_string(),
            price: fields[1].parse()?,
            mileage: fields[2].parse()?,
            body: fields[3].to_string(),
            year: fields[4].parse()?,
        });
    }
    Ok(cars)
}

fn random_input(size: usize) -> Vec<Car> {
    let brands = ["BMW", "Kia", "Toyota", "Ford", "Audi", "Hyundai"];
    let bodies = ["Sedan", "SUV", "Hatchback", "Wagon"];
    let mut generator = rand::thread_rng();
    let mut cars = Vec::with_capacity(size);
    for _ in 0..size {
        cars.push(Car {
            brand: brands[generator.gen_range(0..brands.len())].to_string(),
            price: generator.gen_range(300_000..=7_000_000),
            mileage: generator.gen_range(0..=300_000),
            body: bodies[generator.gen_range(0..bodies.len())].to_string(),
            year: generator.gen_range(2000..=2026),
        });
    }
    cars
}

fn check(car: &Car, criteria: &Criteria) -> bool {
    if car.price < criteria.min_price { return false; }
    if car.price > criteria.max_price { return false; }
    if car.mileage > criteria.max_mileage { return false; }
    if car.year < criteria.min_year { return false; }
    true
}

fn search(cars: &[Car], results: &mut [bool], criteria: &Criteria) {
    for (car, result) in cars.iter().zip(results.iter_mut()) {
        *result = check(car, criteria);
    }
}

fn parallel_search(cars: &[Car], results: &mut [bool], criteria: &Criteria, thread_count: usize) {
    let base = cars.len() / thread_count;
    let remainder = cars.len() % thread_count;
    thread::scope(|scope| {
        let mut remaining_cars = cars;
        let mut remaining_results = results;
        for id in 0..thread_count {
            let count = base + usize::from(id < remainder);
            let (part, rest) = remaining_cars.split_at(count);
            let (output, rest_output) = remaining_results.split_at_mut(count);
            remaining_cars = rest;
            remaining_results = rest_output;
            scope.spawn(move || search(part, output, criteria));
        }
    });
}

fn main() -> Result<(), Box<dyn Error>> {
    let size: usize = read_line("Enter car count:")?.trim().parse()?;
    let thread_count: usize = read_line("Enter thread count:")?.trim().parse()?;
    if size == 0 || size > 10_000_000 || thread_count == 0 || thread_count > size || thread_count > 256 {
        return Err("Incorrect size or thread count".into());
    }
    let mode: u32 = read_line("1 - manual, 2 - random:")?.trim().parse()?;
    let cars = match mode {
        1 => manual_input(size)?,
        2 => random_input(size),
        _ => return Err("Incorrect mode".into()),
    };
    let line = read_line("Enter min price, max price, max mileage, min year:")?;
    let fields: Vec<&str> = line.split_whitespace().collect();
    if fields.len() != 4 { return Err("Expected four criteria".into()); }
    let criteria = Criteria {
        min_price: fields[0].parse()?,
        max_price: fields[1].parse()?,
        max_mileage: fields[2].parse()?,
        min_year: fields[3].parse()?,
    };
    if criteria.min_price > criteria.max_price || criteria.min_year <= 0 {
        return Err("Incorrect criteria".into());
    }
    let mut serial = vec![false; size];
    let mut parallel = vec![false; size];
    let start = Instant::now();
    search(&cars, &mut serial, &criteria);
    let serial_time = start.elapsed().as_secs_f64() * 1000.0;
    let start = Instant::now();
    parallel_search(&cars, &mut parallel, &criteria, thread_count);
    let parallel_time = start.elapsed().as_secs_f64() * 1000.0;
    let mut found = 0;
    for (car, matched) in cars.iter().zip(parallel.iter()) {
        if *matched {
            println!("{} {} {} {} {}", car.brand, car.price, car.mileage, car.body, car.year);
            found += 1;
        }
    }
    println!("Found: {}", found);
    println!("Serial time: {:.6} ms", serial_time);
    println!("Parallel time: {:.6} ms", parallel_time);
    if parallel_time > 0.0 { println!("Speedup: {:.3}", serial_time / parallel_time); }
    println!("Results match: {}", serial == parallel);
    Ok(())
}
