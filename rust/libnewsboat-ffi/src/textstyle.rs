use libnewsboat::textstyle;

#[cxx::bridge(namespace = "newsboat::textstyle::bridged")]
mod bridged {

    extern "Rust" {
        fn stfl_style_string_from(
            fgcolor: &str,
            bgcolor: &str,
            attributes: &[&str],
            output: &mut String,
        ) -> bool;
    }
}

fn stfl_style_string_from(
    fgcolor: &str,
    bgcolor: &str,
    attributes: &[&str],
    output: &mut String,
) -> bool {
    match textstyle::TextStyle::from(fgcolor, bgcolor, attributes) {
        Ok(text_style) => {
            *output = text_style.get_stfl_style_string();
            true
        }
        Err(error) => {
            match error {
                libnewsboat::configparser::ActionHandlerStatus::CustomErrorMessage(message) => {
                    *output = message
                }

                // Should be unreachable as `TextStyle::from()` does not contain a command nor allow less parameters than necessary
                libnewsboat::configparser::ActionHandlerStatus::InvalidCommand => {
                    *output = String::from("Invalid command")
                }
                libnewsboat::configparser::ActionHandlerStatus::TooFewParameters => {
                    *output = String::from("Too few parameters")
                }
            }
            false
        }
    }
}
