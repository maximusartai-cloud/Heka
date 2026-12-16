import getpass
import sys

from safety import password_breach_count


def main():
    print("Password breach check (private: only a 5-character fingerprint is sent).")
    password = getpass.getpass("Type the password to check (nothing is shown or saved): ")
    if not password:
        print("Nothing entered.")
        sys.exit(1)
    try:
        count = password_breach_count(password)
    except Exception as e:
        print(f"Could not reach the breach database: {e}")
        sys.exit(1)
    if count == 0:
        print("Good news: this password was NOT found in any known breach.")
    else:
        print(f"WARNING: this password appeared in {count} known breach(es).")
        print("Change it everywhere you use it, and use a unique password each time.")


if __name__ == "__main__":
    main()
