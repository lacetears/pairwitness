# Pairwitness

Pairwitness compares a ledger with a bank export. For any disputed match, it can show you a second way to pair the records that works just as well.

## Two payments, one reference

The [ledger](examples/ledger.csv) has two $42 payments, A and B. The [bank export](examples/bank.csv) has two $42 deposits, X and Y. A and X share a date. That looks like a good reason to pair them until you add up the differences for both payments.

| Assignment | Days apart | Total |
| --- | --- | --- |
| A → X, B → Y | 0 + 2 | 2 days |
| A → Y, B → X | 1 + 1 | 2 days |

Both assignments match the same number of payments at the same cost. Pairwitness labels A → X **sometimes**. The JSON includes the other assignment under `witness.alternative`.

Now change one cell. In [verified.csv](examples/verified.csv), Y has the reference `invoice4`. B already has `invoice9`, so B and Y can't match. If you keep A with X, B has nowhere to go. A → X becomes **never**, and A → Y becomes **always**.

### Run both exports

You'll need GNU Make and a C++20 compiler with calendar and `std::jthread` support. The second command uses Python 3 to format the JSON.

```sh
make demo
build/pairwitness examples/ledger.csv examples/verified.csv --witness A X | python3 -m json.tool
```

[Terminal recording](docs/demo.cast) · [Read the matching algorithm](docs/algorithms.md)

## Diagnose an import

If a report suddenly has fewer matches, check the date window first. These commands count eligible pairs without printing record IDs.

```sh
build/pairwitness examples/ledger.csv examples/bank.csv --check
build/pairwitness examples/ledger.csv examples/bank.csv --days 0 --check
```

The sample has five eligible pairs within three days and two on the same day. Those counts include a refund. A record can have several candidates and still end up unmatched.

For your own exports, use this exact header and one unquoted row per record.

```csv
id,currency,amount_minor,date,reference
payment_7,USD,4200,2026-04-02,
```

IDs must be unique within each file. Currency and amount must match exactly. A blank reference leaves the match open. Two populated references must agree. See the [CSV rules and size limits](docs/design.md).

## What the labels mean

The solver first matches as many records as possible, then minimizes the total gap in calendar days. The labels describe all assignments that meet both goals. The `selected` flag describes just one of them. Even an **always** match depends on the input rules. Review the evidence before posting a payment.

```mermaid
flowchart LR
    A[CSV exports] --> B[Eligible pairs]
    B --> C[Independent groups]
    C --> D[Minimum-cost maximum flow]
    D --> E[Labels and alternative assignment]
```

Group size matters more than file length in the [sample benchmarks](docs/benchmarks.md). On an Apple M3, 10,000 independent pairs took a median of 16 ms. One dense group of 200 records per side took 34 ms.

Run `make test` for the graph and CLI tests. The [C++ API](include/pairwitness.hpp) also accepts weighted edges directly. Pairwitness runs offline and handles one-to-one matches only.

[Contributing](CONTRIBUTING.md) · [Handling sensitive data](SECURITY.md) · [MIT license](LICENSE)
