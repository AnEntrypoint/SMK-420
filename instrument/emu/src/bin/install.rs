use smk37::keyboard::*;
use smk37::update::*;
use smk37::Report;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let ours = std::fs::read(&a[1]).expect("package");
    let stock = std::fs::read(format!("{}/../stock-016.fwsc", a[3])).expect("stock V016");
    let mut r = Report::default();
    println!("stock V016, then ours");
    if let Some(flash) = through_the_updater(&stock, "stock-016", &like_the_users(&stock), &ours, true, &mut r) {
        let fresh = Keyboard::on(&ours, "fresh", ".", false, None).flash();
        r.expect("the installed application is the package's", fresh[0x4000..0x93000] == flash[0x4000..0x93000]);
        let mut k = Keyboard::on(&ours, "after-016", &a[2], false, Some(&flash));
        guard(&mut k);
        k.wait(6000);
        k.picture("start");
        k.forget();
        k.key(20, true);
        k.wait(300);
        r.expect("it starts and sounds", k.loudest() > 200);
        k.key(20, false);
        r.expect("its start leaves the guarded sectors alone", k.touched.is_empty());
        println!("ours, then stock V016");
        through_the_updater(&ours, "ours", &k.flash(), &stock, false, &mut r);
    }
    std::process::exit((r.failed > 0) as i32);
}
