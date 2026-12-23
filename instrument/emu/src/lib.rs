pub mod keyboard;
pub mod update;

#[derive(Default)]
pub struct Report { pub failed: u32 }
impl Report {
    pub fn expect(&mut self, what: &str, right: bool) {
        println!("  {} {what}", if right { "ok  " } else { "FAIL" });
        self.failed += !right as u32;
    }
}
