# HTTP service with identity and storage

<img src="resources/app-icon.svg" width="56" height="56" alt="Application icon">

From this directory run the tests and review the schema plan.

```sh
hapanta test workspace.hap
hapanta db plan .
```

Apply the reviewed plan, enroll your local account and start the development server.

```sh
hapanta db migrate .
hapanta account add .
hapanta run .
```

On the printed origin, `GET /live` checks the process and `GET /health` checks database readiness. Visit `/login` and verify the fingerprint. Approve only a code you requested with `hapanta account approve . CODE` in another terminal. Signed-in users can read `/openapi.json`. Revoke local enrollment with `hapanta account remove .`.

## User endpoints

The gateway authenticates the enrolled account and manages the session. Registration creates one application user per verified tenant and subject. Contact email and phone are editable data and do not grant sign-in access.

| Endpoint | Required access | JSON body |
| --- | --- | --- |
| `GET /login` | Public | Redirects to the gateway sign-in page |
| `POST /register` | `users.register` | `{"email":"me@example.org"}` |
| `GET /me` | `users.read` | Returns the current user and revision |
| `PUT /me/description` | `users.read` and `users.write` | `{"revision":1,"description":"About me"}` |
| `PUT /me/email` | `users.read` and `users.write` | `{"revision":2,"email":"new@example.org"}` |
| `PUT /me/phone` | `users.read` and `users.write` | `{"revision":3,"phone":"+49123456789"}` |

Send JSON with `Content-Type: application/json`. Use the revision returned by the last successful operation. A stale revision or duplicate registration returns 409. A blank phone clears the number. The development account receives the rights declared in [workspace.hap](workspace.hap).

## Request flow

- [main.hap](main.hap) starts the gateway. [service.hap](service.hap) connects the identity provider, database and logger for both the live server and [test fixtures](fixture.hap).
- [Security](security/access.hap) derives the tenant and subject from verified identity.
- [Controllers](controllers/users.hap) bind [typed contracts](controllers/contracts.hap) and map service outcomes to JSON or problem responses.
- [Services](services/users.hap) apply [validation rules](services/validation.hap) and [revision checks](services/changes.hap) before writing. Run `hapanta test services` for the [service tests](services/tests.hap) alone.
- [Repositories](repositories/users.hap) own the user table and conditional writes. [data.hap](data.hap) exposes the schema to the database operator.

Keep operational state under `state/` private. The workspace configures local development. Choose deployment bindings separately.

[The package](package.hap) embeds [the Hapanta icon](resources/app-icon.svg) as `env.resources.icon`. Replace this project mark with your own SVG before distributing the service unless you have separate permission to use it.

## Check the API offline

```sh
hapanta build --target test-services
hapanta build --target check-api
```

`test-services` runs the [service tests](services/tests.hap) for input validation and revision conflicts. `check-api` runs those tests and the [HTTP fixtures](tests.hap), then checks the exposed controller contracts and their dependencies. Both tasks work without a running server, a migrated database or an enrolled account.

Use `hapanta build --list` to see the available tasks and profiles.
