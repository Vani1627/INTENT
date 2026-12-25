import sys


def main():
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else 10000
    total = 0
    index = 0
    while index < limit:
        total += index
        index += 1
    print(total)


if __name__ == "__main__":
    main()
