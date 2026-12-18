document.getElementById('browser-dialog').onclick = async () => {
  const output = document.getElementById('result');
  try {
    const result = await window.dialogDemo.open();
    output.textContent = result.choice === 'ok' ? 'Browser dialog: OK' : 'Browser dialog: cancelled';
  } catch (error) {
    output.textContent = error.message;
  }
};
