# Hapanta account profiles

[All tools](../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Use `hapanta account` to map local users to tenants, subjects and rights in a local JSON file.

## Quick start

In a scratch directory, create a profile for the current user, inspect it and remove the entry.

```sh
hapanta account add team.json "@current" north alice view edit
hapanta account list team.json
hapanta account remove team.json "@current"
```

The first command creates the file if it is missing. Listing an existing profile prints its JSON and leaves the file unchanged.

## Usage

```text
hapanta account list FILE.json
hapanta account add FILE.json USER TENANT SUBJECT [RIGHT...]
hapanta account remove FILE.json USER
```

Use a local user name or `@current`. The [driver](../../compiler/driver/account.cpp) resolves that name to a security identifier on Windows or a user ID on Linux and macOS, acquires a lock for the edit and runs [main.hap](main.hap) with access to the profile's directory. No project enrollment or user creation takes place in these file commands. For the project forms, see [development identities](../../docs/library/guides/application/host.md#http-and-development-identities).

The program uses `std.io.fs.ReadBytes`, `std.formats.json.Decode` and `std.formats.json.Encode` to validate and transform a profile. It checks the 1 MiB limit on input and encoded output and publishes through `std.io.fs.ReplaceBytes`. A duplicate account or tenant and subject pair is rejected. Repeated rights for a new account collapse to one entry. Removal clears the associated rights.

## Build and test

The [request parser](request.hap) checks the arguments from the driver before the first file read. The [profile model](profile/model.hap) handles identity, rights and edits as values. The [store](profile/store.hap) reads and replaces the profile with `std.io.fs`. Exercise the [profile tests](tests.hap) without touching a user account.

The `check-profiles` target checks just the model and JSON store.

```sh
hapanta check tools/accounts/workspace.hap
hapanta build tools/accounts/workspace.hap --target check-profiles
hapanta test tools/accounts/workspace.hap
```

The compiler build stages [the profile tool](main.hap) under `tools/accounts` beside the compiler. The [Windows command test](../../compiler/tests/app/accounts_test.go) uses a temporary profile. The [Linux and macOS tests](../../compiler/tests/app/administration_posix_test.go) exercise account enrollment in a generated project.

```sh
cmake --build --preset verify --target hapanta
ctest --preset verify -R "^(account_command|platform[.]administration)$"
```
