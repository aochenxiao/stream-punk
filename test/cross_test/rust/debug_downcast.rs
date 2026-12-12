use std::any::Any;
use std::collections::HashMap;

fn main() {
    // 测试1: Vec<Box<dyn Any>> 的 downcast
    println!("=== Test 1: Vec<Box<dyn Any>> downcast ===");
    let inner: Vec<Box<dyn Any>> = vec![Box::new(42i32)];
    let boxed: Box<dyn Any> = Box::new(inner);
    match boxed.downcast::<Vec<Box<dyn Any>>>() {
        Ok(v) => println!("  downcast OK, len={}", v.len()),
        Err(_) => println!("  downcast FAILED"),
    }

    // 测试2: HashMap<String, Box<dyn Any>> 的 downcast
    println!("=== Test 2: HashMap<String, Box<dyn Any>> downcast ===");
    let mut map: HashMap<String, Box<dyn Any>> = HashMap::new();
    map.insert("key".to_string(), Box::new(100i32));
    let boxed: Box<dyn Any> = Box::new(map);
    match boxed.downcast::<HashMap<String, Box<dyn Any>>>() {
        Ok(m) => println!("  downcast OK, len={}", m.len()),
        Err(_) => println!("  downcast FAILED"),
    }

    // 测试3: Box<dyn Any> 内嵌 Box<Box<dyn Any>> 的 downcast
    println!("=== Test 3: Box<Box<dyn Any>> inside Vec<Box<dyn Any>> ===");
    let inner: Vec<Box<dyn Any>> = vec![
        Box::new(Box::new(10i32) as Box<dyn Any>),
        Box::new(Box::new(20i32) as Box<dyn Any>),
    ];
    let boxed: Box<dyn Any> = Box::new(inner);
    match boxed.downcast::<Vec<Box<dyn Any>>>() {
        Ok(v) => {
            println!("  downcast OK, len={}", v.len());
            for (i, item) in v.iter().enumerate() {
                match item.downcast_ref::<i32>() {
                    Some(val) => println!("  item[{}] = i32({})", i, val),
                    None => println!("  item[{}] = not i32", i),
                }
            }
        }
        Err(_) => println!("  downcast FAILED"),
    }

    // 测试4: 直接使用 type_name 检查
    println!("=== Test 4: type_name checks ===");
    let v: Vec<Box<dyn Any>> = vec![];
    println!("  Vec<Box<dyn Any>> type: {}", std::any::type_name::<Vec<Box<dyn Any>>>());
    let h: HashMap<String, Box<dyn Any>> = HashMap::new();
    println!("  HashMap<String, Box<dyn Any>> type: {}", std::any::type_name::<HashMap<String, Box<dyn Any>>>());
}