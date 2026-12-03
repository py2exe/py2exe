from cryptography.fernet import Fernet

data_in = b"Test text to be encrypted."

fernet = Fernet(Fernet.generate_key())
data_out = fernet.decrypt(fernet.encrypt(data_in))

print(f"'{data_in.decode('utf-8')}' should be equal to '{data_out.decode('utf-8')}'")
assert data_in == data_out
